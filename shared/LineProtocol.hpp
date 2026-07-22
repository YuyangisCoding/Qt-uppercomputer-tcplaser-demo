#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

namespace LineProtocol {

inline QByteArray frame(const QString& message)
{
    QByteArray bytes = message.toUtf8();
    bytes.append('\n');
    return bytes;
}

// TCP is a byte stream. A single readyRead() may contain:
//   - part of one application message,
//   - exactly one message,
//   - or several messages.
//
// We therefore keep a persistent receive buffer and extract complete
// newline-delimited messages.
inline QList<QString> takeCompleteLines(QByteArray& receiveBuffer)
{
    QList<QString> messages;

    while (true) {
        const qsizetype newlineIndex = receiveBuffer.indexOf('\n');

        if (newlineIndex < 0) {
            break;
        }

        QByteArray line = receiveBuffer.left(newlineIndex);
        receiveBuffer.remove(0, newlineIndex + 1);

        if (!line.isEmpty() && line.endsWith('\r')) {
            line.chop(1);
        }

        messages.push_back(QString::fromUtf8(line));
    }

    return messages;
}

} // namespace LineProtocol
