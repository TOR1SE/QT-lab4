#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QString>
#include <QByteArray>

// 一行一条 JSON 消息，以 '\n' 分隔，避免 TCP 粘包问题。
// 所有文本字段都放在 JSON 里，换行会被自动转义，不会破坏分帧。

namespace Proto {

inline QByteArray frame(const QJsonObject &obj)
{
    QJsonDocument doc(obj);
    return doc.toJson(QJsonDocument::Compact) + '\n';
}

inline bool parse(const QByteArray &line, QJsonObject &out)
{
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(line, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return false;
    out = doc.object();
    return true;
}

inline QString stringField(const QJsonObject &obj, const char *key)
{
    return obj.value(QString::fromLatin1(key)).toString();
}

inline QStringList stringListField(const QJsonObject &obj, const char *key)
{
    QStringList list;
    const QJsonArray arr = obj.value(QString::fromLatin1(key)).toArray();
    for (const QJsonValue &v : arr)
        list << v.toString();
    return list;
}

inline QJsonArray toJsonArray(const QStringList &list)
{
    QJsonArray arr;
    for (const QString &s : list)
        arr.append(s);
    return arr;
}

} // namespace Proto

#endif // PROTOCOL_H
