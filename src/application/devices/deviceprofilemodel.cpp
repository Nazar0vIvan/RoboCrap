#include "deviceprofilemodel.h"

#include "devices/abstractdevice.h"
#include "scene/jsondocumentio.h"

#include <QCoreApplication>
#include <QDebug>
#include <utility>

DeviceProfileModel::DeviceProfileModel(QObject* parent) : QAbstractTableModel(parent)
{
  load();
}

int DeviceProfileModel::rowCount(const QModelIndex& parent) const
{
  return parent.isValid() ? 0 : m_devices.size();
}

int DeviceProfileModel::columnCount(const QModelIndex& parent) const
{
  return parent.isValid() ? 0 : ColumnCount;
}

QVariant DeviceProfileModel::data(const QModelIndex& index, int role) const
{
  if (!index.isValid() || index.row() >= m_devices.size()) return {};
  const auto& profile = m_devices.at(index.row());
  if (role == DriverRole) return profile.value("driver");
  if (role != Qt::DisplayRole || index.column() >= StatusColumn) return {};

  static const char* const keys[] = {"name", "localAddress", "localPort", "peerAddress",
                                     "peerPort", "protocol", "openMode"};
  if (index.column() == PeerPortColumn && !profile.contains("peerPort")) return tr("Learned");
  const auto value = profile.value(keys[index.column()]);
  if (value.toString().isEmpty() || (value.typeId() == QMetaType::Int && value.toInt() < 0))
    return tr("N/D");
  return value;
}

QVariant DeviceProfileModel::headerData(int section, Qt::Orientation orientation, int role) const
{
  if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
    return {};
  }

  switch (section) {
    case DeviceColumn: return tr("Device");
    case LocalAddressColumn: return tr("Local Address");
    case LocalPortColumn: return tr("Local Port");
    case PeerAddressColumn: return tr("Peer Address");
    case PeerPortColumn: return tr("Peer Port");
    case ProtocolColumn: return tr("Protocol");
    case OpenModeColumn: return tr("Open Mode");
    case StatusColumn: return tr("Status");
    case ActionColumn: return tr("Action");
    default: return {};
  }
}

QHash<int, QByteArray> DeviceProfileModel::roleNames() const
{
  auto roles = QAbstractTableModel::roleNames();
  roles.insert(DriverRole, "driver");
  return roles;
}

QVariantMap DeviceProfileModel::device(int row) const
{
  if (row < 0 || row >= m_devices.size()) return {};
  const auto& profile = m_devices.at(row);
  const auto endpoints = parseSocketEndpoints(profile);
  // Profiles require dotted-decimal IPv4, not abbreviated or hexadecimal addresses.
  if (!endpoints || endpoints->localAddress.protocol() != QAbstractSocket::IPv4Protocol
      || endpoints->peerAddress.protocol() != QAbstractSocket::IPv4Protocol
      || endpoints->localAddress.toString() != profile.value("localAddress").toString()
      || endpoints->peerAddress.toString() != profile.value("peerAddress").toString()) {
    qWarning() << "Invalid devices.json endpoints for" << profile.value("name");
    return {};
  }
  return profile;
}

void DeviceProfileModel::load()
{
  const auto path = QCoreApplication::applicationDirPath() + QStringLiteral("/devices.json");
  const auto [root, error] = JsonDocumentIo::readObjectFile(path);
  if (!error.isEmpty()) {
    qWarning().noquote() << path << error;
    return;
  }

  const auto devices = root.value("devices").toArray();
  m_devices.reserve(devices.size());
  for (const auto& value : devices) {
    if (!value.isObject()) continue;
    const auto obj = value.toObject();
    QVariantMap profile;
    for (const auto key : {"name", "driver", "localAddress", "peerAddress", "protocol", "openMode"})
      profile.insert(key, obj.value(key).toString());
    profile.insert("localPort", obj.value("localPort").toInt(-1));
    if (profile.value("driver").toString() != "rsi")
      profile.insert("peerPort", obj.value("peerPort").toInt(-1));
    m_devices.append(std::move(profile));
  }
}
