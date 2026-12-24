#include "OverlayCommon.hpp"

#include <util/base.h>

#include <QApplication>
#include <QFontDatabase>
#include <QPainter>
#include <QPolygonF>
#include <QScreen>
#include <QWidget>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif
#endif

void InitOverlayWidget(QWidget *widget, const QString &windowTitle)
{
	widget->setWindowFlags(Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool |
			       Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus);
	widget->setWindowTitle(windowTitle);
	widget->setAttribute(Qt::WA_TranslucentBackground);
	widget->setAttribute(Qt::WA_ShowWithoutActivating);
	widget->setAttribute(Qt::WA_TransparentForMouseEvents);
}

void ConfigureOverlayWindow(QWidget *widget)
{
#ifdef _WIN32
	HWND hwnd = reinterpret_cast<HWND>(widget->winId());
	if (!hwnd)
		return;
	if (!SetWindowDisplayAffinity(hwnd, WDA_EXCLUDEFROMCAPTURE)) {
		blog(LOG_WARNING,
		     "[obs-recording-notifications] could not hide '%s' from screen capture (error %lu); "
		     "it may appear in recordings",
		     widget->windowTitle().toUtf8().constData(), GetLastError());
	}
	LONG_PTR ex = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
	SetWindowLongPtr(hwnd, GWL_EXSTYLE, ex | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW);
#else
	Q_UNUSED(widget);
#endif
}

void ShowOverlayOnTop(QWidget *widget)
{
	widget->show();
	widget->raise();
#ifdef _WIN32
	if (HWND hwnd = reinterpret_cast<HWND>(widget->winId())) {
		SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
			     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
	}
#endif
}

QString ResolveTitleFontFamily()
{
	static QString family;
	if (family.isEmpty()) {
		Q_INIT_RESOURCE(resources);
		int id = QFontDatabase::addApplicationFont(":/recnotify/Inter-SemiBold.ttf");
		if (id >= 0) {
			const QStringList families = QFontDatabase::applicationFontFamilies(id);
			if (!families.isEmpty())
				family = families.first();
		}
		if (family.isEmpty())
			family = "Segoe UI";
	}
	return family;
}

void DrawVectorIcon(QPainter &p, const QRectF &r, const QColor &color, NotifyIconKind kind)
{
	p.save();
	const qreal stroke = qMax(1.6, r.width() * 0.095);
	QPen pen(color, stroke, Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin);
	p.setPen(pen);
	p.setBrush(Qt::NoBrush);

	const QPointF c = r.center();
	const qreal rad = r.width() * 0.40;
	const QRectF arcRect(c.x() - rad, c.y() - rad, rad * 2.0, rad * 2.0);

	switch (kind) {
	case NotifyIconKind::RecordStart: {
		p.drawArc(arcRect, -90 * 16, -260 * 16);

		p.setPen(Qt::NoPen);
		p.setBrush(color);
		p.drawEllipse(c, rad * 0.36, rad * 0.36);

		const qreal nodeR = stroke * 0.95;
		p.drawEllipse(QPointF(c.x(), c.y() + rad), nodeR, nodeR);

		const qreal ax = c.x() + rad;
		const qreal ay = c.y() + stroke * 0.45;
		const qreal hs = stroke * 1.45;
		QPolygonF arrow;
		arrow << QPointF(ax, ay + hs * 0.65) << QPointF(ax - hs * 0.85, ay - hs * 0.65)
		      << QPointF(ax + hs * 0.85, ay - hs * 0.65);
		p.drawPolygon(arrow);
		break;
	}

	case NotifyIconKind::Pause: {
		p.setPen(Qt::NoPen);
		p.setBrush(color);
		const qreal barH = r.height() * 0.80;
		const qreal barW = barH * (128.0 / 448.0);
		const qreal gap = barW;
		const qreal top = c.y() - barH * 0.5;
		const qreal radius = barW * 0.11;
		p.drawRoundedRect(QRectF(c.x() - gap * 0.5 - barW, top, barW, barH), radius, radius);
		p.drawRoundedRect(QRectF(c.x() + gap * 0.5, top, barW, barH), radius, radius);
		break;
	}

	case NotifyIconKind::Clapperboard: {
		p.setPen(Qt::NoPen);
		p.setBrush(color);
		const qreal cw = r.width() * 0.78;
		const qreal bodyH = r.height() * 0.46;
		const qreal clapH = r.height() * 0.18;
		const qreal left = c.x() - cw * 0.5;
		const qreal bodyTop = c.y() - r.height() * 0.08;

		p.drawRoundedRect(QRectF(left, bodyTop, cw, bodyH), 2.5, 2.5);

		p.save();
		p.translate(left, bodyTop - 2.0);
		p.rotate(-12.0);
		p.drawRoundedRect(QRectF(0.0, -clapH, cw, clapH), 2.0, 2.0);

		p.setBrush(QColor(8, 8, 10, 255));
		for (int i = 0; i < 3; i++) {
			const qreal sx = cw * (0.18 + i * 0.28);
			const qreal sw = cw * 0.11;
			QPolygonF stripe;
			stripe << QPointF(sx, -clapH - 1.0) << QPointF(sx + sw, -clapH - 1.0)
			       << QPointF(sx + sw - clapH * 0.55, 1.0) << QPointF(sx - clapH * 0.55, 1.0);
			p.drawPolygon(stripe);
		}
		p.restore();
		break;
	}

	case NotifyIconKind::Replay: {
		p.drawArc(arcRect, -118 * 16, -148 * 16);
		p.drawArc(arcRect, 62 * 16, -148 * 16);

		p.setPen(Qt::NoPen);
		p.setBrush(color);
		p.drawEllipse(c, rad * 0.36, rad * 0.36);

		const qreal hs = stroke * 1.45;
		const qreal tx = c.x() + stroke * 0.45;
		const qreal ty = c.y() - rad;
		QPolygonF topArrow;
		topArrow << QPointF(tx + hs * 0.70, ty) << QPointF(tx - hs * 0.65, ty - hs * 0.85)
			 << QPointF(tx - hs * 0.65, ty + hs * 0.85);
		p.drawPolygon(topArrow);

		const qreal bx = c.x() - stroke * 0.45;
		const qreal by = c.y() + rad;
		QPolygonF botArrow;
		botArrow << QPointF(bx - hs * 0.70, by) << QPointF(bx + hs * 0.65, by - hs * 0.85)
			 << QPointF(bx + hs * 0.65, by + hs * 0.85);
		p.drawPolygon(botArrow);
		break;
	}

	case NotifyIconKind::Broadcast: {
		QPen wavePen(color, stroke * 0.82, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
		p.setPen(wavePen);
		const qreal innerR = rad * 0.62;
		const qreal outerR = rad * 1.02;
		QRectF innerRect(c.x() - innerR, c.y() - innerR, innerR * 2.0, innerR * 2.0);
		QRectF outerRect(c.x() - outerR, c.y() - outerR, outerR * 2.0, outerR * 2.0);
		p.drawArc(innerRect, -42 * 16, 84 * 16);
		p.drawArc(innerRect, 138 * 16, 84 * 16);
		p.drawArc(outerRect, -48 * 16, 96 * 16);
		p.drawArc(outerRect, 132 * 16, 96 * 16);

		p.setPen(Qt::NoPen);
		p.setBrush(color);
		p.drawEllipse(c, rad * 0.28, rad * 0.28);
		break;
	}

	case NotifyIconKind::Warning: {
		// Solid triangle; the round-joined outline gives it soft corners.
		const qreal corner = r.width() * 0.14;
		const qreal halfW = r.width() * 0.46 - corner * 0.5;
		const qreal top = c.y() - r.height() * 0.42 + corner * 0.5;
		const qreal bottom = c.y() + r.height() * 0.40 - corner * 0.5;
		QPolygonF triangle;
		triangle << QPointF(c.x(), top) << QPointF(c.x() + halfW, bottom) << QPointF(c.x() - halfW, bottom);
		p.setPen(QPen(color, corner, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
		p.setBrush(color);
		p.drawPolygon(triangle);

		// Exclamation mark in the banner's background color.
		const qreal markW = r.width() * 0.10;
		const qreal markTop = c.y() - r.height() * 0.14;
		const qreal markH = r.height() * 0.27;
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(8, 8, 10, 255));
		p.drawRoundedRect(QRectF(c.x() - markW * 0.5, markTop, markW, markH), markW * 0.5, markW * 0.5);
		p.drawEllipse(QPointF(c.x(), c.y() + r.height() * 0.245), markW * 0.62, markW * 0.62);
		break;
	}
	}
	p.restore();
}

QScreen *ResolveTargetScreen(const QString &screenName)
{
	if (!screenName.isEmpty()) {
		for (QScreen *s : QApplication::screens()) {
			if (s->name() == screenName)
				return s;
		}
	}
	return QApplication::primaryScreen();
}
