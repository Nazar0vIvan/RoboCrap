#pragma once

#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>

namespace Status {
Q_NAMESPACE
QML_NAMED_ELEMENT(Status)
enum Kind { Info, Guidance, Error };
Q_ENUM_NS(Kind)
}

struct StatusMessage
{
  Q_GADGET
  QML_VALUE_TYPE(statusMessage)
  QML_STRUCTURED_VALUE
  Q_PROPERTY(QString text MEMBER text FINAL)
  Q_PROPERTY(Status::Kind kind MEMBER kind FINAL)
public:
  QString text;
  Status::Kind kind = Status::Info;
};
