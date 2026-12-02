#pragma once

#include <QObject>
#include <QByteArray>
#include <QDataStream>
#include <QString>
#include <QDateTime>
#include <QIODevice>
#include <QVariant>
#include <QVariantMap>
#include <QMetaType>
#include <QList>

// Stateless PLC frame builder/parser; Q_GADGET only for the Q_ENUM metadata of the protocol enums.
class PlcMessageManager
{
  Q_GADGET

public:
	static constexpr int RESP_SIZE = 32;

  enum MessageError : quint8 { // E, F
    BAD_MAGIC = 0xE0, // 224
    BAD_VER   = 0xE1, // 225
    BAD_TYPE  = 0xE2, // 226
    BAD_TID   = 0xE3, // 227
    BAD_MLEN  = 0xE4, // 228
    BAD_PLEN  = 0xE5, // 229
    BAD_CMD   = 0xE6, // 230
    BAD_DEV   = 0xE7, // 231
    BAD_MOD   = 0xE8, // 232
    BAD_ADDR  = 0xE9, // 233
    BAD_COUNT = 0xEA, // 234
    BAD_AND   = 0xEB, // 235
    BAD_OR    = 0xEC, // 236
    BAD_DATA  = 0xED, // 237
    BAD_RAW   = 0xEE, // 238
    BAD_RESP  = 0xEF, // 239
    BAD_CHG   = 0xF0, // 240
    BAD_VAR   = 0xF1, // 241
    BAD_ATTR  = 0xF2,  // 242
    NOERR     = 0x00
  };
  Q_ENUM(MessageError)

  enum Type : quint8 { // A
    REQ      = 0xA0,
    RESP_OK  = 0xA3,
    RESP_ERR = 0xAC,
    CHG      = 0xAF
  };
  Q_ENUM(Type)

  enum CMD : quint8 { // B
    READ_IO   = 0xB0,
    READ_REG  = 0xB3,
    WRITE_IO  = 0xB5,
    WRITE_REG = 0xB6,
    WRITE_RAW = 0xB9,
    SNAPSHOT  = 0xBA,
    SET_VAR   = 0xBC,
    NOCMD     = 0xBF
  };
  Q_ENUM(CMD)

  enum VAR_TYPE : quint8 { // C, equal to the PLC DUT E_VARTYPE
    RUN_PROG     = 0xC0,
    ROBOT_RESUME = 0xC3,
    ROBOT_ABORT  = 0xC5
  };
  Q_ENUM(VAR_TYPE)

  // RobotIo motion ownership in the matched version-2 PLC project.
  enum MotionState { Locked, Ready, Owned, ResumeQualified, Tripped };

  enum CHG_TYPE : quint8 { // D
    IOs        = 0xD0  // IO bytes and the start-sequence step/program/result
  };
  Q_ENUM(CHG_TYPE)

  enum DEV : quint16 {
    X = 0x0058,
    Y = 0x0059,
    D = 0x0044,
  };
  Q_ENUM(DEV)

  struct Header {
    quint16 magic = 0xAA55;
    quint8  ver = VER;
    quint8  type;
    quint8  tid;
    quint8  len;
  };

  struct ParseResult {
    QVariant data; // QByteArray, Header, QVariantMap
    MessageError error = MessageError::NOERR;
    QVariant note = 0;

    bool ok() const { return error == NOERR; }
  };

  ParseResult buildReq(const QVariantMap& req, quint8 tid) const;
  ParseResult outputRequest(const QVariantMap& args) const;
  ParseResult robotProgramRequest(const QVariantMap& args) const;
	ParseResult parseMessage(const QByteArray& message) const;

private:
  ParseResult buildReqPayload(const QVariantMap& req) const;
  QByteArray buildHeader(Type type, quint8 tid, quint8 len) const;

	ParseResult parseHeader(const QByteArray& headerBytesIn) const;
  ParseResult parseRespOk(const QByteArray& payload, quint8 tid) const;
  ParseResult parseRespErr(const QByteArray& payload, quint8 tid) const;
  ParseResult parseStateChange(const QByteArray& payload) const;

  static bool isValidType(quint8 type);
  static bool isValidDev(quint16 dev);
  static bool isValidMod(quint8 module);
  static bool isValidVar(quint8 var);

  static QVariantList byteToBits(quint8 value);
  // The common state bytes of SNAPSHOT and IOs.
  static QVariantMap ioState(const QByteArray& bytes);

  static constexpr quint16 MAGIC = 0xAA55;
  static constexpr quint8  VER   = 0x03;
  static constexpr int HEADER_SIZE = 6; // bytes actually written

};

Q_DECLARE_METATYPE(PlcMessageManager::Header)
