#ifndef VALUE_FORMAT_H
#define VALUE_FORMAT_H

#include <QString>
#include <QVariant>

/// Formats a D-Bus value for display: lists as [a,b], maps as {'k': v}, invalid values as '-'.
QString formatVariant(const QVariant &value);

/// True for a string that holds a JSON object or array.
bool isJson(const QVariant &value);

/// These reformat valid JSON as text, so that key order and number spelling are kept.
QString indentJson(const QString &json);
QString compactJson(const QString &json);

#endif
