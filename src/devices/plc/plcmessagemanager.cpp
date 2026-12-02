#include "devices/plc/plcmessagemanager.h"

#include <cmath>
#include <limits>
#include <optional>

namespace {

std::optional<quint16> readUInt16(
    const QVariant& value, quint16 maximum = std::numeric_limits<quint16>::max())
{
  if (value.isNull()) return std::nullopt;

  const QMetaType type = value.metaType();
  const int id = type.id();

  const bool isNum =
     type.flags().testFlag(QMetaType::IsEnumeration)
     || id == QMetaType::Char
     || id == QMetaType::SChar
     || id == QMetaType::UChar
     || id == QMetaType::Short
     || id == QMetaType::UShort
     || id == QMetaType::Int
     || id == QMetaType::UInt
     || id == QMetaType::Long
     || id == QMetaType::ULong
     || id == QMetaType::LongLong
     || id == QMetaType::ULongLong
     || id == QMetaType::Float
     || id == QMetaType::Double;

  if (!isNum) return std::nullopt;

  bool ok = false;
  const double val = value.toDouble(&ok);

  if (!ok || !std::isfinite(val) || val < 0.0 || std::trunc(val) != val
      || val > static_cast<double>(maximum)) return std::nullopt;

  return static_cast<quint16>(val);
}

std::optional<quint8> readUInt8(const QVariant& value)
{
  const auto number = readUInt16(value, std::numeric_limits<quint8>::max());
  return number ? std::optional<quint8>(static_cast<quint8>(*number)) : std::nullopt;
}

// Payload lengths in bytes; each reply's length is checked before it is decoded.
constexpr int WriteIoReplyLength = 6;  // cmd, status, dev (2), module, state
constexpr int IoStateLength = 11;
constexpr int SnapshotReplyLength = 2 + IoStateLength;
constexpr int SetVarReplyLength = 4;   // cmd, status, var, attr
constexpr int ErrorReplyLength = 4;    // cmd, err, code (2)
constexpr int IoChangeLength = 1 + IoStateLength;

} // namespace

// PUBLIC

PlcMessageManager::ParseResult PlcMessageManager::buildReq(const QVariantMap& req, quint8 tid) const {
  const ParseResult payloadRes = buildReqPayload(req);
  if (!payloadRes.ok()) {
    return payloadRes;
  }
  const QByteArray payload = payloadRes.data.toByteArray();
  const QByteArray header = buildHeader(Type::REQ, tid, static_cast<quint8>(payload.size()));
  return { header + payload };
}

PlcMessageManager::ParseResult PlcMessageManager::outputRequest(const QVariantMap& args) const
{
  const auto module = readUInt8(args.value("module"));
  if (!module || !isValidMod(*module))
    return {QVariant(), BAD_MOD, args.value("module")};

  const auto index = readUInt8(args.value("index"));
  if (!index || *index >= 8)
    return {QVariant(), BAD_ADDR, args.value("index")};

  const QVariant enabled = args.value("enabled");
  if (enabled.isNull() || enabled.metaType().id() != QMetaType::Bool)
    return {QVariant(), BAD_DATA, enabled};

  const quint8 bit = static_cast<quint8>(1u << *index);
  return {QVariantMap{
    {"cmd", CMD::WRITE_IO},
    {"module", *module},
    {"plcCommandStamp", args.value("plcCommandStamp")},
    {"andMask", static_cast<quint8>(0xFFu ^ bit)},
    {"orMask", enabled.toBool() ? bit : quint8(0)}
  }};
}

PlcMessageManager::ParseResult PlcMessageManager::robotProgramRequest(const QVariantMap& args) const
{
  // RoboCrap programs 1..4; the PLC presents program - 1 on its two PGNO outputs.
  const auto program = readUInt8(args.value("program"));
  if (!program || *program < 1 || *program > 4)
    return {QVariant(), BAD_DATA, args.value("program")};

  return {QVariantMap{
    {"cmd", CMD::SET_VAR},
    {"var", VAR_TYPE::RUN_PROG},
    {"plcCommandStamp", args.value("plcCommandStamp")},
    {"attr", *program}, {"executionId", args.value("executionId")}, {"jobId", args.value("jobId")}
  }};
}

PlcMessageManager::ParseResult PlcMessageManager::parseMessage(const QByteArray& resp) const
{
  if (resp.size() < HEADER_SIZE)
    return { QVariantMap(), BAD_MLEN, resp.size() };

	ParseResult hdrRes = parseHeader(resp.left(HEADER_SIZE));
  if (!hdrRes.ok())
    return hdrRes;

  Header header = hdrRes.data.value<Header>();

  if (resp.size() != RESP_SIZE)
    return { QVariantMap(), BAD_PLEN, resp.size()};

  if (HEADER_SIZE + header.len > resp.size())
    return {QVariantMap(), BAD_PLEN, header.len};

  const QByteArray payload = resp.mid(HEADER_SIZE, header.len);

  switch (header.type) {
    case Type::RESP_OK:
      return parseRespOk(payload, header.tid);
    case Type::RESP_ERR:
      return parseRespErr(payload, header.tid);
    case Type::CHG:
      return parseStateChange(payload);
    default:
      return {QVariantMap(), BAD_RESP, header.type};
  }
}

// PRIVATE

PlcMessageManager::ParseResult PlcMessageManager::buildReqPayload(const QVariantMap& req) const {

  QByteArray payload;
  QDataStream ds(&payload, QIODevice::WriteOnly);
  ds.setByteOrder(QDataStream::BigEndian);

  // The PC sends only WRITE_IO, SNAPSHOT and SET_VAR; any other command is rejected below.
  const auto cmd = readUInt8(req.value("cmd"));
  if (!cmd)
    return {QVariant(), BAD_CMD, req.value("cmd")};

  const quint8 flags = *cmd == CMD::SNAPSHOT ? req.value("owner").value<quint8>()
      : *cmd == CMD::WRITE_IO && req.contains("executionId") ? 1 : 0;
  ds << *cmd << flags;

  switch (*cmd) {
    case CMD::WRITE_IO: {
      const auto module = readUInt8(req.value("module"));
      if (!module || !isValidMod(*module))
        return {QVariant(), BAD_MOD, req.value("module")};

      const auto andMask = readUInt8(req.value("andMask"));
      if (!andMask)
        return {QVariant(), BAD_AND, req.value("andMask")};

      const auto orMask = readUInt8(req.value("orMask"));
      if (!orMask)
        return {QVariant(), BAD_OR, req.value("orMask")};

      ds << static_cast<quint16>(DEV::Y)
         << quint8()
         << *module
         << *andMask
         << *orMask;
      break;
    }
    case CMD::SNAPSHOT: {
      break;
    }
    case CMD::SET_VAR: {
      const auto var = readUInt8(req.value("var"));
      if (!var || !isValidVar(*var))
        return {QVariant(), BAD_VAR, req.value("var")};

      const auto attr = readUInt8(req.value("attr"));
      if (!attr)
        return {QVariant(), BAD_ATTR, req.value("attr")};

      ds << *var << *attr;
			break;
    }
		default:
      return {QVariant(), BAD_CMD, *cmd};
  }
  return { payload };
}

QByteArray PlcMessageManager::buildHeader(Type type, quint8 tid, quint8 len) const {
  QByteArray out;
  QDataStream ds(&out, QIODevice::WriteOnly);
  ds.setByteOrder(QDataStream::BigEndian);
  ds << MAGIC << quint8(VER) << quint8(type) << quint8(tid) << quint8(len);
  return out;
}

PlcMessageManager::ParseResult PlcMessageManager::parseHeader(const QByteArray& headerBytesIn) const
{
  if (headerBytesIn.size() < HEADER_SIZE) {
    return { QVariant(), BAD_MLEN, headerBytesIn.size() };
  }

  QByteArray headerBytes = headerBytesIn.left(HEADER_SIZE);
  QDataStream in(&headerBytes, QIODevice::ReadOnly);
  in.setByteOrder(QDataStream::BigEndian);

  Header h;
  in >> h.magic >> h.ver >> h.type >> h.tid >> h.len;

  if (h.magic != MAGIC)
    return {QVariant::fromValue(h), BAD_MAGIC, h.magic};

  if (h.ver != VER)
    return {QVariant::fromValue(h), BAD_VER, h.ver};

  if (!isValidType(h.type))
    return {QVariant::fromValue(h), BAD_TYPE, h.type};

  return { QVariant::fromValue(h) };
}

PlcMessageManager::ParseResult PlcMessageManager::parseRespOk(const QByteArray& payload, quint8 tid) const
{
  QDataStream ds(payload);
  ds.setByteOrder(QDataStream::BigEndian);

  quint8 cmd = 0;
  quint8 status = 0;

  ds >> cmd >> status;
  if (ds.status() != QDataStream::Ok)
    return {QVariant(), BAD_PLEN, payload.size()};
  if (status != 0) return {QVariant(), BAD_RESP, status};

  QVariantMap out{
    {"type", Type::RESP_OK},
    {"tid", tid},
    {"cmd", cmd},
    {"status", status}
  };

  // Replies exist only for the commands the PC sends; any other command is BAD_CMD below.
  switch (cmd) {
    case CMD::WRITE_IO: {
      if (payload.size() != WriteIoReplyLength)
        return {QVariant(), BAD_PLEN, payload.size()};

      quint16 dev = 0;
      quint8 module = 0;
      quint8 state = 0;

      ds >> dev >> module >> state;
      if (ds.status() != QDataStream::Ok)
        return {QVariant(), BAD_PLEN, payload.size()};

      if (!isValidDev(dev))
        return {QVariant(), BAD_DEV, dev};
      if (!isValidMod(module))
        return {QVariant(), BAD_MOD, module};

      out["dev"] = dev;
      out["module"] = module;
      out["state"] = byteToBits(state);
      break;
    }

    case CMD::SNAPSHOT: {
      // Same content as the IO change frame, so the heartbeat repairs a lost change frame.
      if (payload.size() != SnapshotReplyLength)
        return {QVariant(), BAD_PLEN, payload.size()};
      out.insert(ioState(payload.mid(2, IoStateLength))); // After cmd and status.
      break;
    }

    case CMD::SET_VAR: {
      if (payload.size() != SetVarReplyLength)
        return {QVariant(), BAD_PLEN, payload.size()};

      quint8 var = 0;
      quint8 attr = 0;

      ds >> var >> attr;
      if (ds.status() != QDataStream::Ok)
        return {QVariant(), BAD_PLEN, payload.size()};

      if (!isValidVar(var))
        return {QVariant(), BAD_VAR, var};

      out["var"] = var;
      out["attr"] = attr;
      break;
    }

    default:
      return {QVariant(), BAD_CMD, cmd};
  }

  return {out};
}

PlcMessageManager::ParseResult PlcMessageManager::parseRespErr(const QByteArray& payload, quint8 tid) const
{
  if (payload.size() != ErrorReplyLength)
    return {QVariant(), BAD_PLEN, payload.size()};

  QDataStream ds(payload);
  ds.setByteOrder(QDataStream::BigEndian);

  quint8 cmd = 0;
  quint8 err = 0;
  quint16 code = 0;

  ds >> cmd >> err >> code;
  if (ds.status() != QDataStream::Ok)
    return {QVariant(), BAD_PLEN, payload.size()};

  return {QVariantMap{
    {"type", Type::RESP_ERR},
    {"tid", tid},
    {"cmd", cmd},
    {"err", err},
    {"code", code}
  }};
}

PlcMessageManager::ParseResult PlcMessageManager::parseStateChange(const QByteArray& payload) const
{
  QDataStream ds(payload);
  ds.setByteOrder(QDataStream::BigEndian);

  quint8 chg = 0;
  ds >> chg;
  if (ds.status() != QDataStream::Ok)
    return {QVariant(), BAD_PLEN, payload.size()};

  QVariantMap out{
    {"type", Type::CHG},
    {"chg", chg}
  };

  switch (chg) {
    case IOs: {
      if (payload.size() != IoChangeLength)
        return {QVariant(), BAD_PLEN, payload.size()};
      out.insert(ioState(payload.mid(1, IoStateLength))); // After the chg type.
      break;
    }

    default:
      return {QVariant(), BAD_CHG, chg};
  }

  return {out};
}

bool PlcMessageManager::isValidType(quint8 type) {
  return type == Type::REQ      ||
         type == Type::RESP_OK  ||
         type == Type::RESP_ERR ||
         type == Type::CHG;
}

bool PlcMessageManager::isValidMod(quint8 module) {
  return module == 1 || module == 2;
}

bool PlcMessageManager::isValidDev(quint16 dev) {
  return dev == DEV::X ||
         dev == DEV::Y ||
         dev == DEV::D;
}

bool PlcMessageManager::isValidVar(quint8 var) {
  return var == VAR_TYPE::RUN_PROG ||
         var == VAR_TYPE::ROBOT_RESUME ||
         var == VAR_TYPE::ROBOT_ABORT;
}

QVariantList PlcMessageManager::byteToBits(quint8 value) {
  QVariantList bits; bits.reserve(8);
  for (int i = 0; i < 8; ++i)
    bits.append( ((value >> i) & 0x01) != 0 );
  return bits;
}

// The sequencer uses program zero for Resume. SelectedProgram retains the original number.
QVariantMap PlcMessageManager::ioState(const QByteArray& bytes) {
  QDataStream ds(bytes);
  ds.setByteOrder(QDataStream::BigEndian);
  quint8 x1 = 0;
  quint8 y1 = 0;
  quint8 x2 = 0;
  quint8 y2 = 0;
  quint8 step = 0;
  quint8 program = 0;
  quint8 result = 0;
  quint8 selected = 0, completion = 0, motion = 0, qualified = 0;
  ds >> x1 >> y1 >> x2 >> y2 >> step >> program >> result >> selected >> completion >> motion >> qualified;
  return {
    {"x1", byteToBits(x1)},
    {"y1", byteToBits(y1)},
    {"x2", byteToBits(x2)},
    {"y2", byteToBits(y2)},
    {"robotStep", step},
    {"robotProgram", program},
    {"robotResult", result}, {"selectedProgram", selected}, {"completion", completion}, {"motionState", motion},
    {"qualifiedPrograms", qualified}
  };
}
