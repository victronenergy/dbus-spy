#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QTemporaryFile>
#include <veutil/qt/ve_qitem.hpp>

#include "favorites_list_model.h"
#include "objects_screen.h"
#include "object_list_model.h"
#include "object_listview.h"
#include "value_format.h"

ObjectsScreen::ObjectsScreen(const QString &title, AbstractObjectListModel *model,
							 FavoritesListModel *favorites, QObject *parent):
	QObject(parent),
	mModel(model),
	mFavorites(favorites)
{
	mTitleWindow = newwin(1, getmaxx(stdscr), 0, 0);
	wmove(mTitleWindow, 0, 0);
	wattron(mTitleWindow, COLOR_PAIR(1));
	wprintw(mTitleWindow, "%s", title.toUtf8().data());
	wattroff(mTitleWindow, COLOR_PAIR(1));
	wrefresh(mTitleWindow);

	mListViewWindow = newwin(getmaxy(stdscr) - 2, getmaxx(stdscr), 1, 0);
	keypad(mListViewWindow, true);
	mListView = new ObjectListView{model, mListViewWindow, this};
	mListView->setFavorites(mFavorites);
	if (model != favorites)
		mListView->setFavorites(favorites);
	refresh();
}

ObjectsScreen::~ObjectsScreen()
{
	delwin(mTitleWindow);
	delwin(mListViewWindow);
}

bool ObjectsScreen::handleInput(wint_t c)
{
	if (mEditForm == nullptr)
	{
		if (c >= '0' && c <= '9')
		{
			int digit = int(c) - '0';
			if (!(digit == 0 && mPendingCount == 0))
				mPendingCount = mPendingCount * 10 + digit;
			return true;
		}
		int count = mPendingCount;
		mPendingCount = 0;
		switch (c)
		{
		case KEY_LEFT:
			emit goBack();
			return true;
		case 'r':
			repaint();
			return true;
		case KEY_ENTER:
		case '\n':
		{
			VeQItem *item = mListView->model()->getItem(mListView->getSelection());
			if (item != nullptr && isJson(item->getValue()))
				editJson(item);
			else
				startEdit("Edit value: ", mListView->getValue(mListView->getSelection()));
			refresh();
			return true;
		}
		case 'V':
			if (mListView->hasRange())
				mListView->cancelRange();
			else
				mListView->startRange();
			return true;
		case 0x1B: // escape
			if (!mListView->hasRange())
				return false;
			mListView->cancelRange();
			return true;
		case 'f':
		{
			int row = mListView->getSelection();
			VeQItem *item = mListView->model()->getItem(row);
			if (item == nullptr)
				return true;
			bool add = !mFavorites->hasItem(item);
			if (mListView->hasRange())
			{
				int lo = qMin(mListView->rangeAnchor(), row);
				int hi = qMax(mListView->rangeAnchor(), row);
				applyFavoriteRange(lo, hi, add);
				mListView->cancelRange();
			}
			else if (count > 1)
			{
				int hi = qMin(row + count - 1, mListView->model()->rowCount() - 1);
				applyFavoriteRange(row, hi, add);
				mListView->setSelection(qMin(hi + 1, mListView->model()->rowCount() - 1));
			}
			else
			{
				if (add)
					mFavorites->addItem(item);
				else
					mFavorites->removeItem(item);
				/// @todo EV Ugly construction. updateItem should be called by the listview via signals
				/// from mFavorites.
				mListView->updateItem(item);
			}
			return true;
		}
		case '+':
		case '-':
		{
			if (mModel != mFavorites)
				return false;
			int row = mListView->getSelection();
			VeQItem *item = mListView->model()->getItem(row);
			bool moved = c == '+' ? mFavorites->moveUp(item) : mFavorites->moveDown(item);
			if (moved)
				mListView->setSelection(mFavorites->indexOf(item));
			return true;
		}
		case 'g':
		{
			int row = mListView->getSelection();
			VeQItem *item = mListView->model()->getItem(row);
			if (item == nullptr)
				return true;
			if (mListView->showText())
				item->getText(true);
			else
				item->getValue(true);
			return true;
		}
		case 't':
			mListView->setShowText(!mListView->showText());
			refresh();
			return true;
		default:
			return mListView->handleInput(c);
		}
	}
	else
	{
		switch (c)
		{
		case KEY_LEFT:
			c = REQ_PREV_CHAR;
			break;
		case KEY_RIGHT:
			c = REQ_NEXT_CHAR;
			break;
		case KEY_HOME:
			c = REQ_BEG_LINE;
			break;
		case KEY_END:
			c = REQ_END_LINE;
			refresh();
			break;
		case KEY_BACKSPACE:
		case 127:
			c = REQ_DEL_PREV;
			break;
		case 0x014A: // delete key?
			c = REQ_DEL_CHAR;
			break;
		case KEY_ENTER:
		case '\n':
		{
			QVariant qv;
			QString v = getEditValue();
			bool ok = false;
			VeQItem *item = mListView->model()->getItem(mListView->getSelection());
			if (item != nullptr && item->getValue().typeId() == QMetaType::QString) {
				qv = v;
			} else if (v.startsWith("[") && v.endsWith("]")) {
				v = v.mid(1, v.size() - 2);
				QStringList parts = v.split(',', Qt::SkipEmptyParts);

				const bool allInts = std::all_of(parts.begin(), parts.end(),
					[](const QString& v){ bool ok = false; v.toLong(&ok); return ok; });
				const bool allDoubles = std::all_of(parts.begin(), parts.end(),
					[](const QString& v){ bool ok = false; v.toDouble(&ok); return ok; });

				if (allInts) {
					QList<int> ints;
					for (const QString &part : parts)
						ints.append(part.toLong());
					qv = QVariant::fromValue(ints);
				} else if (allDoubles) {
					QList<double> doubles;
					for (const QString &part : parts)
						doubles.append(part.toDouble());
					qv = QVariant::fromValue(doubles);
				} else {
					QStringList list;
					for (const QString &part : parts)
						list.append(part);
					qv = QVariant::fromValue(list);
				}
			} else {
				int i = v.toLong(&ok);
				if (ok) {
					qv = i;
				} else {
					double d = v.toDouble(&ok);
					if (ok) {
						qv = d;
					} else {
						qv = v;
					}
				}
			}
			if (item != nullptr)
				setValue(item, qv);
			endEdit();
			refresh();
			return true;
		}
		case 0x1B: // escape
			endEdit();
			refresh();
			return true;
		default:
			form_driver_w(mEditForm, OK, c);
			wrefresh(mEditWindow);
			return true;
		}

		if (c != 0) {
			form_driver(mEditForm, c);
			wrefresh(mEditWindow);
		}

		return true;
	}
}

void ObjectsScreen::applyFavoriteRange(int lo, int hi, bool add)
{
	for (int i = lo; i <= hi; ++i) {
		VeQItem *item = mListView->model()->getItem(i);
		if (item == nullptr)
			continue;
		if (add && !mFavorites->hasItem(item))
			mFavorites->addItem(item);
		else if (!add && mFavorites->hasItem(item))
			mFavorites->removeItem(item);
	}
	repaint();
}

void ObjectsScreen::repaint()
{
	wrefresh(mTitleWindow);
	wclear(mListViewWindow);
	mListView->redraw();
	wrefresh(mListViewWindow);
}

QString ObjectsScreen::getEditValue() const
{
	if (mEditForm == nullptr)
		return QString{};
	form_driver(mEditForm, REQ_VALIDATION);
	QString r = QString::fromUtf8(field_buffer(mEditFields[0], 0));
	return r.trimmed();
}

void ObjectsScreen::startEdit(const QString &description, const QString &text)
{
	if (mEditForm != nullptr)
		return;
	int y = getmaxy(stdscr) - 1;
	int x0 = description.size();
	mEditFields[0] = new_field(1, getmaxx(stdscr) - x0, 0, 0, 0, 0);
	mEditFields[1] = 0;
	set_field_buffer(mEditFields[0], 0, text.toUtf8().data());
	mEditForm = new_form(mEditFields);
	int rows = 0;
	int cols = 0;
	scale_form(mEditForm, &rows, &cols);
	mEditWindow = newwin(rows, cols, y, x0);
	keypad(mEditWindow, true);
	set_form_win(mEditForm, mEditWindow);
	set_form_sub(mEditForm, derwin(mEditWindow, rows, cols, 0, 0));
	post_form(mEditForm);
	wrefresh(mEditWindow);
	set_current_field(mEditForm, mEditFields[0]);
	curs_set(1);

	mvprintw(y, 0, "%s", description.toUtf8().data());
	wmove(mEditWindow, 0, 0);
}

void ObjectsScreen::editJson(VeQItem *item)
{
	const QString original = item->getValue().toString();
	QTemporaryFile file{QDir::tempPath() + "/dbus-spy-XXXXXX.json"};
	const QByteArray indented = indentJson(original).toUtf8() + '\n';
	// A file cut short, say on a full disk, would read back as an edit, or clear the value.
	if (!file.open() || file.write(indented) != indented.size() || !file.flush())
		return;
	file.close();

	QString editor = qEnvironmentVariable("EDITOR");
	if (editor.isEmpty())
		editor = "nano";
	// BusyBox vi opens +N as a file; vi and vim both take -c N.
	const bool isVi = QFileInfo(editor.section(' ', 0, 0)).fileName().startsWith("vi");
	int line = 0;
	// The event loop does not run until this returns, so the item stays valid and the
	// selection stays on it.
	for (;;) {
		def_prog_mode();
		endwin();
		QString command = editor;
		if (line > 0)
			command += (isVi ? " -c " : " +") + QString::number(line);
		command += " '" + file.fileName() + "'";
		int status = system(command.toUtf8().data());
		reset_prog_mode();
		refresh();
		if (status != 0)
			return;

		// Reopen by name: an editor may write a new file in its place, and file still holds the
		// old one.
		QFile edited{file.fileName()};
		if (!edited.open(QIODevice::ReadOnly))
			return;
		const QByteArray json = edited.readAll();
		if (json.trimmed().isEmpty()) {
			setValue(item, QString{});
			return;
		}
		QJsonParseError error;
		QJsonDocument::fromJson(json, &error);
		if (error.error == QJsonParseError::NoError) {
			const QString compact = compactJson(QString::fromUtf8(json));
			if (compact != compactJson(original))
				setValue(item, compact);
			return;
		}

		const QString before = QString::fromUtf8(json.left(error.offset));
		line = before.count('\n') + 1;
		int y = getmaxy(stdscr) - 1;
		mvprintw(y, 0, "Invalid JSON (enter: edit, esc: discard), line %d column %d: %s", line,
				 int(before.size() - before.lastIndexOf('\n')), error.errorString().toUtf8().data());
		nodelay(stdscr, FALSE);
		int c;
		do {
			c = getch();
		} while (c != '\n' && c != KEY_ENTER && c != 0x1B);
		nodelay(stdscr, TRUE);
		move(y, 0);
		clrtoeol();
		if (c == 0x1B)
			return;
	}
}

void ObjectsScreen::setValue(VeQItem *item, const QVariant &value)
{
	move(getmaxy(stdscr) - 1, 0);
	clrtoeol();
	connect(item, &VeQItem::setValueResult, this, &ObjectsScreen::onSetValueResult,
			Qt::UniqueConnection);
	item->setValue(value);
}

void ObjectsScreen::onSetValueResult(const VeQItemEvent *result)
{
	// Services refuse a value with a code above 0, which veutil does not count as an error.
	if (result->hasResponseCode() && result->responseCode() == 0)
		return;
	const QString reason = result->hasResponseCode()
			? QString::number(result->responseCode()) : result->what();
	attron(A_BOLD | COLOR_PAIR(4));
	mvprintw(getmaxy(stdscr) - 1, 0, "Write to %s refused: %s",
			 static_cast<VeQItem *>(sender())->id().toUtf8().data(), reason.toUtf8().data());
	attroff(A_BOLD | COLOR_PAIR(4));
	clrtoeol();
	refresh();
}

void ObjectsScreen::endEdit()
{
	if (mEditForm == nullptr)
		return;
	curs_set(0);
	int y = getmaxy(stdscr) - 1;
	move(y, 0);
	clrtoeol();
	unpost_form(mEditForm);
	delwin(mEditWindow);
	free_form(mEditForm);
	free_field(mEditFields[0]);
	mEditForm = nullptr;
}
