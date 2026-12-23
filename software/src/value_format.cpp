#include <QDBusVariant>
#include <QJsonDocument>
#include <QStringList>

#include "value_format.h"

QString formatVariant(const QVariant &value)
{
	// Workaround: the standard demarshall function does not convert QBusVariant objects to
	// QVariants. This causes problems in com.victronenergy.system/pvinverterids.
	if (value.canConvert<QDBusVariant>())
	{
		QDBusVariant v = qvariant_cast<QDBusVariant>(value);
		return formatVariant(v.variant());
	}
	switch (value.typeId()) {
	case QMetaType::UChar:
		return QString::number(value.toUInt());
	case QMetaType::Double:
		return QString::number(value.toDouble());
	case QMetaType::UnknownType:
		return "-";
	case QMetaType::QStringList:
		return "[" + value.toStringList().join(",") + "]";
	case QMetaType::QVariantList:
	{
		QList<QVariant> list = value.toList();
		QString r = "[";
		for (QVariant &v: list)
		{
			r.append(formatVariant(v));
			r.append(',');
		}
		if (r.size() > 1)
			r.chop(1);
		r.append("]");
		return r;
	}
	case QMetaType::QVariantMap:
	{
		QMap<QString, QVariant> map = value.toMap();
		QString r = "{";
		for (auto it = map.begin(); it != map.end(); ++it)
			r.append(QString("'%1': %2,").arg(it.key(), formatVariant(it.value())));
		if (r.size() > 1)
			r.chop(1);
		r.append("}");
		return r;
	}
	default:
		return value.toString();
	}
}

bool isJson(const QVariant &value)
{
	if (value.typeId() != QMetaType::QString)
		return false;
	// The parser accepts an object or an array only, not a bare number or string.
	QJsonParseError error;
	QJsonDocument::fromJson(value.toString().toUtf8(), &error);
	return error.error == QJsonParseError::NoError;
}

static QString reformatJson(const QString &json, bool indent)
{
	QString r;
	int depth = 0;
	bool inString = false;
	bool afterOpen = false;
	auto newLine = [&] {
		if (indent)
			r += '\n' + QString(2 * depth, ' ');
	};
	for (int i = 0; i < json.size(); ++i) {
		QChar c = json[i];
		if (inString) {
			r += c;
			if (c == '\\')
				r += json[++i];
			else if (c == '"')
				inString = false;
			continue;
		}
		if (c.isSpace())
			continue;
		bool closes = c == '}' || c == ']';
		depth -= closes;
		// Keep an empty object or array on one line.
		if (afterOpen != closes)
			newLine();
		r += c;
		afterOpen = c == '{' || c == '[';
		depth += afterOpen;
		if (c == ',')
			newLine();
		else if (c == ':' && indent)
			r += ' ';
		inString = c == '"';
	}
	return r;
}

QString indentJson(const QString &json)
{
	return reformatJson(json, true);
}

QString compactJson(const QString &json)
{
	return reformatJson(json, false);
}
