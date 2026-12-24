#pragma once

#include <QColor>
#include <QRectF>
#include <QString>

class QPainter;
class QScreen;
class QWidget;

enum class NotifyIconKind : int {
	RecordStart,
	Pause,
	Clapperboard,
	Replay,
	Broadcast,
	Warning,
};

void DrawVectorIcon(QPainter &p, const QRectF &r, const QColor &color, NotifyIconKind kind);
QString ResolveTitleFontFamily();

// The named monitor, or the primary one when it is empty or unplugged.
QScreen *ResolveTargetScreen(const QString &screenName);

// Window setup shared by everything drawn on top of the desktop.
void InitOverlayWidget(QWidget *widget, const QString &windowTitle);
void ConfigureOverlayWindow(QWidget *widget); // call from showEvent()
void ShowOverlayOnTop(QWidget *widget);
