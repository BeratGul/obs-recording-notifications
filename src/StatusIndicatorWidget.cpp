#include "StatusIndicatorWidget.hpp"

#include <QPainter>
#include <QScreen>

StatusIndicatorWidget::StatusIndicatorWidget(const QString &windowTitle)
{
	InitOverlayWidget(this, windowTitle);
}

void StatusIndicatorWidget::UpdateState(const RecNotifyConfig &cfg, bool recActive, bool recPaused, bool replayActive,
		 bool streamActive)
{
	entries.clear();
	if (cfg.showStatusIndicator) {
		if (recActive) {
			if (recPaused)
				entries.push_back({NotifyIconKind::Pause, QColor("#FFB300")});
			else
				entries.push_back({NotifyIconKind::RecordStart, QColor("#E53935")});
		}
		if (replayActive)
			entries.push_back({NotifyIconKind::Replay, QColor("#0096FF")});
		if (streamActive)
			entries.push_back({NotifyIconKind::Broadcast, QColor("#9146FF")});
	}

	if (entries.isEmpty()) {
		hide();
		return;
	}

	opacity = qBound(15, cfg.indicatorOpacityPct, 100) / 100.0;
	QScreen *screen = ResolveTargetScreen(cfg.screenName);
	if (!screen) {
		hide();
		return;
	}

	QRect scr = screen->availableGeometry();
	tileSize = qMax(24, qRound(screen->geometry().height() / 48.0));
	spacing = qMax(5, qRound(tileSize * 0.20));
	const int pad = 2;
	const int w = pad * 2 + static_cast<int>(entries.size()) * tileSize +
		      static_cast<int>(entries.size() - 1) * spacing;
	const int h = pad * 2 + tileSize;

	const int margin = qMax(8, qRound(screen->geometry().height() * 0.011));
	const bool isLeft = (cfg.indicatorCorner == 1 || cfg.indicatorCorner == 3);
	const bool isBottom = (cfg.indicatorCorner == 2 || cfg.indicatorCorner == 3);
	const int x = isLeft ? (scr.x() + margin) : (scr.x() + scr.width() - w - margin);
	const int y = isBottom ? (scr.y() + scr.height() - h - margin) : (scr.y() + margin);

	setGeometry(x, y, w, h);
	ShowOverlayOnTop(this);
	update();
}

void StatusIndicatorWidget::paintEvent(QPaintEvent *)
{
	if (entries.isEmpty())
		return;
	QPainter p(this);
	p.setRenderHint(QPainter::Antialiasing, true);
	p.setOpacity(opacity);

	const int pad = 2;
	const qreal radius = qMax(4.0, tileSize * 0.19);
	const qreal iconDim = tileSize * 0.58;
	const qreal iconInset = (tileSize - iconDim) * 0.5;

	for (int i = 0; i < entries.size(); i++) {
		const qreal x = pad + i * (tileSize + spacing);
		const QRectF tile(x + 0.5, pad + 0.5, tileSize - 1.0, tileSize - 1.0);
		p.setPen(QPen(QColor(255, 255, 255, 14), 1.0));
		p.setBrush(QColor(10, 11, 14, 210));
		p.drawRoundedRect(tile, radius, radius);

		const QRectF iconRect(x + iconInset, pad + iconInset, iconDim, iconDim);
		DrawVectorIcon(p, iconRect, entries[i].color, entries[i].kind);
	}
}

void StatusIndicatorWidget::showEvent(QShowEvent *e)
{
	QWidget::showEvent(e);
	ConfigureOverlayWindow(this);
}
