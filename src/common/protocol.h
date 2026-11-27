#pragma once

#include <QByteArray>
#include <QDataStream>
#include <QJsonDocument>
#include <QJsonObject>

namespace heli {
namespace protocol {

constexpr quint32 kMaximumMessageSize = 1024U * 1024U;
constexpr const char *kServerName = "heli-control";

inline QByteArray encode(const QJsonObject &message)
{
    const QByteArray payload = QJsonDocument(message).toJson(QJsonDocument::Compact);
    QByteArray frame;
    QDataStream stream(&frame, QIODevice::WriteOnly);
    stream.setByteOrder(QDataStream::BigEndian);
    stream << static_cast<quint32>(payload.size());
    frame.append(payload);
    return frame;
}

inline bool takeMessage(QByteArray &buffer, QJsonObject &message)
{
    const int headerSize = static_cast<int>(sizeof(quint32));
    if (buffer.size() < headerSize) {
        return false;
    }

    QDataStream stream(buffer.left(headerSize));
    stream.setByteOrder(QDataStream::BigEndian);
    quint32 payloadSize = 0;
    stream >> payloadSize;
    if (payloadSize > kMaximumMessageSize) {
        buffer.clear();
        return false;
    }
    if (buffer.size() < headerSize + static_cast<int>(payloadSize)) {
        return false;
    }

    const QByteArray payload = buffer.mid(headerSize, static_cast<int>(payloadSize));
    buffer.remove(0, headerSize + static_cast<int>(payloadSize));
    const QJsonDocument document = QJsonDocument::fromJson(payload);
    if (!document.isObject()) {
        return false;
    }
    message = document.object();
    return true;
}

}  // namespace protocol
}  // namespace heli
