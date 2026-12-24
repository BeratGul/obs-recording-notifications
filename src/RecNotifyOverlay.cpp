#include "RecNotifyOverlay.hpp"

#include <obs-frontend-api.h>

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QScreen>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>
#include <QVariantAnimation>
#include <QWidget>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif
#endif

static QString ResolveTitleFontFamily()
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

enum class NotifyIconKind {
	RecordStart,
	Pause,
	Clapperboard,
	Replay,
	Broadcast,
};

static void DrawVectorIcon(QPainter &p, const QRectF &r, const QColor &color, NotifyIconKind kind)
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
	}
	p.restore();
}

static QScreen *ResolveTargetScreen(const QString &screenName)
{
	if (!screenName.isEmpty()) {
		for (QScreen *s : QApplication::screens()) {
			if (s->name() == screenName)
				return s;
		}
	}
	return QApplication::primaryScreen();
}

class NotifyBannerWidget : public QWidget {
public:
	using IconKind = NotifyIconKind;

	explicit NotifyBannerWidget(const QString &windowTitle)
		: QWidget(nullptr, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool |
					   Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus)
	{
		setWindowTitle(windowTitle);
		setAttribute(Qt::WA_TranslucentBackground);
		setAttribute(Qt::WA_ShowWithoutActivating);
		setAttribute(Qt::WA_TransparentForMouseEvents);

		holdTimer.setSingleShot(true);
		connect(&holdTimer, &QTimer::timeout, this, [this]() { AnimateOut(); });

		dimTimer.setSingleShot(true);
		connect(&dimTimer, &QTimer::timeout, this, [this]() {
			if (phase != Phase::Shown)
				return;
			dimAnim.stop();
			dimAnim.setStartValue(bannerOpacity);
			dimAnim.setEndValue(pauseTargetOpacity);
			dimAnim.start();

			if (minimizeOnStandby) {
				minimizeAnim.stop();
				minimizeAnim.setStartValue(minimizeProgress);
				minimizeAnim.setEndValue(1.0);
				minimizeAnim.start();
			}
		});

		dimAnim.setDuration(1100);
		dimAnim.setEasingCurve(QEasingCurve::InOutSine);
		connect(&dimAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
			bannerOpacity = v.toReal();
			update();
		});

		minimizeAnim.setDuration(650);
		minimizeAnim.setEasingCurve(QEasingCurve::InOutCubic);
		connect(&minimizeAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
			minimizeProgress = v.toReal();
			const qreal compactW = CompactBannerWidth();
			accentWidth = width() - (width() - compactW) * minimizeProgress;
			bodyWidth = qMax(0.0, accentWidth - stripeWidth);
			update();
		});

		stageTimer.setSingleShot(true);
		connect(&stageTimer, &QTimer::timeout, this, [this]() {
			if (phase == Phase::Opening) {
				bodyAnim.setDuration(450);
				bodyAnim.setEasingCurve(QEasingCurve::OutCubic);
				bodyAnim.setStartValue(0.0);
				bodyAnim.setEndValue(static_cast<qreal>(width() - stripeWidth));
				bodyAnim.start();

				textAnim.setDuration(320);
				textAnim.setEasingCurve(QEasingCurve::OutCubic);
				textAnim.setStartValue(0.0);
				textAnim.setEndValue(1.0);
				textAnim.start();
			} else if (phase == Phase::Closing) {
				accentAnim.setDuration(380);
				accentAnim.setEasingCurve(QEasingCurve::InCubic);
				accentAnim.setStartValue(accentWidth);
				accentAnim.setEndValue(0.0);
				accentAnim.start();
			}
		});

		accentAnim.setDuration(420);
		accentAnim.setEasingCurve(QEasingCurve::OutCubic);
		connect(&accentAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
			accentWidth = v.toReal();
			update();
		});
		connect(&accentAnim, &QVariantAnimation::finished, this, [this]() {
			if (phase == Phase::Closing) {
				phase = Phase::Hidden;
				hide();
			}
		});

		bodyAnim.setDuration(320);
		bodyAnim.setEasingCurve(QEasingCurve::OutExpo);
		connect(&bodyAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
			bodyWidth = v.toReal();
			update();
		});
		connect(&bodyAnim, &QVariantAnimation::finished, this, [this]() {
			if (phase == Phase::Opening) {
				phase = Phase::Shown;
				if (autoHideMs > 0)
					holdTimer.start(autoHideMs);
				else
					dimTimer.start(1500);
			}
		});

		textAnim.setDuration(240);
		textAnim.setEasingCurve(QEasingCurve::OutCubic);
		connect(&textAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
			textProgress = v.toReal();
			update();
		});
	}

	void ApplyLayout(const RecNotifyConfig &cfg, int verticalStackOffset)
	{
		targetScreenName = cfg.screenName;
		corner = cfg.corner;
		pauseTargetOpacity = qBound(10, cfg.pauseOpacityPct, 100) / 100.0;
		minimizeOnStandby = cfg.minimizePaused;
		stackOffset = verticalStackOffset;
	}

	void ShowBanner(const QString &titleText, const QString &subtitleText, const QColor &accent,
			IconKind icon, int holdDurationMs)
	{
		title = titleText;
		subtitle = subtitleText;
		accentColor = accent;
		iconKind = icon;
		autoHideMs = holdDurationMs;

		StopAnimations();
		UpdateGeometryFromScreen();
		bannerOpacity = 1.0;
		minimizeProgress = 0.0;

		accentWidth = 0.0;
		bodyWidth = 0.0;
		textProgress = 0.0;
		phase = Phase::Opening;

		show();
		raise();
#ifdef _WIN32
		if (HWND hwnd = reinterpret_cast<HWND>(winId())) {
			SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
				     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
		}
#endif

		accentAnim.setDuration(420);
		accentAnim.setEasingCurve(QEasingCurve::OutCubic);
		accentAnim.setStartValue(0.0);
		accentAnim.setEndValue(static_cast<qreal>(width()));
		accentAnim.start();

		stageTimer.start(160);
	}

	void AnimateOut()
	{
		if (!isVisible() || phase == Phase::Hidden || phase == Phase::Closing) {
			return;
		}

		StopAnimations();
		phase = Phase::Closing;

		textAnim.setDuration(160);
		textAnim.setEasingCurve(QEasingCurve::InQuad);
		textAnim.setStartValue(textProgress);
		textAnim.setEndValue(0.0);
		textAnim.start();

		if (bodyWidth > 1.0) {
			bodyAnim.setDuration(380);
			bodyAnim.setEasingCurve(QEasingCurve::InOutCubic);
			bodyAnim.setStartValue(bodyWidth);
			bodyAnim.setEndValue(0.0);
			bodyAnim.start();
			stageTimer.start(150);
		} else {
			accentAnim.setDuration(380);
			accentAnim.setEasingCurve(QEasingCurve::InCubic);
			accentAnim.setStartValue(accentWidth);
			accentAnim.setEndValue(0.0);
			accentAnim.start();
		}
	}

	void HideImmediately()
	{
		StopAnimations();
		phase = Phase::Hidden;
		accentWidth = 0.0;
		bodyWidth = 0.0;
		textProgress = 0.0;
		minimizeProgress = 0.0;
		hide();
	}

protected:
	void paintEvent(QPaintEvent *) override
	{
		QPainter p(this);
		p.setOpacity(bannerOpacity);
		p.setRenderHint(QPainter::Antialiasing, true);
		p.setRenderHint(QPainter::TextAntialiasing, true);

		const int w = width();
		const int h = height();
		const bool isLeft = (corner == 1 || corner == 3);

		const qreal visibleAccent = qMax(0.0, accentWidth - bodyWidth);
		if (visibleAccent > 0.5) {
			QRectF accentRect = isLeft ? QRectF(bodyWidth, 0.0, visibleAccent, h)
						   : QRectF(w - accentWidth, 0.0, visibleAccent, h);
			p.fillRect(accentRect, accentColor);
		}

		if (bodyWidth > 0.5) {
			QRectF bodyRect = isLeft ? QRectF(0.0, 0.0, bodyWidth, h)
						 : QRectF(w - bodyWidth, 0.0, bodyWidth, h);
			p.fillRect(bodyRect, QColor(8, 8, 10, 245));

			p.save();
			p.setClipRect(bodyRect);
			p.setOpacity(bannerOpacity * textProgress);

			const int padX = qMax(14, w / 22);
			const int rawSlide = qRound((1.0 - textProgress) * 16.0);
			const int slideOffset = isLeft ? -rawSlide : rawSlide;
			const int iconSize = qMax(34, qRound(h * 0.42));
			const int iconLeftMargin = qMax(14, qRound(w * 0.04)) + 2;
			const int iconTextGap = qMax(14, qRound(w * 0.04));
			const int leftInset = isLeft ? 0 : stripeWidth;
			const int rightInset = isLeft ? stripeWidth : 0;
			const int minShift = (!isLeft && minimizeProgress > 0.001)
						     ? qRound(minimizeProgress * (w - CompactBannerWidth()))
						     : 0;
			const int iconX = leftInset + iconLeftMargin + slideOffset + minShift;
			const int iconY = (h - iconSize) / 2;

			DrawIcon(p, QRectF(iconX, iconY, iconSize, iconSize));

			const qreal labelAlpha = qBound(0.0, 1.0 - minimizeProgress * 2.2, 1.0);
			if (labelAlpha > 0.01) {
				p.setOpacity(bannerOpacity * textProgress * labelAlpha);
				const int textBaseLeft = leftInset + iconLeftMargin + iconSize + iconTextGap;
				const int contentLeft = textBaseLeft + slideOffset + minShift;
				const int contentWidth = w - textBaseLeft - padX - rightInset;

				QFont titleFont(ResolveTitleFontFamily(), qMax(14, h / 6));
				titleFont.setWeight(QFont::DemiBold);
				p.setFont(titleFont);
				p.setPen(accentColor);

				if (subtitle.isEmpty()) {
					QRect titleRect(contentLeft, 1, contentWidth, h);
					p.drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter, title);
				} else {
					QRect titleRect(contentLeft, h / 6, contentWidth, h / 2);
					p.drawText(titleRect, Qt::AlignLeft | Qt::AlignVCenter, title);

					QFont subFont("Segoe UI", qMax(10, h / 10));
					p.setFont(subFont);
					p.setPen(QColor(235, 235, 240));
					QString elidedSub = QFontMetrics(subFont).elidedText(
						subtitle, Qt::ElideMiddle, contentWidth);
					QRect subRect(contentLeft, h / 2 + 2, contentWidth, h / 3);
					p.drawText(subRect, Qt::AlignLeft | Qt::AlignVCenter, elidedSub);
				}
			}

			p.restore();
		}
	}

	void showEvent(QShowEvent *e) override
	{
		QWidget::showEvent(e);
#ifdef _WIN32
		HWND hwnd = reinterpret_cast<HWND>(winId());
		if (hwnd) {
			SetWindowDisplayAffinity(hwnd, WDA_EXCLUDEFROMCAPTURE);
			LONG_PTR ex = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
			SetWindowLongPtr(hwnd, GWL_EXSTYLE,
					 ex | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW);
		}
#endif
	}

private:
	void DrawIcon(QPainter &p, const QRectF &r) const
	{
		DrawVectorIcon(p, r, accentColor, iconKind);
	}

	enum class Phase {
		Hidden,
		Opening,
		Shown,
		Closing,
	};

	void StopAnimations()
	{
		holdTimer.stop();
		dimTimer.stop();
		stageTimer.stop();
		accentAnim.stop();
		bodyAnim.stop();
		textAnim.stop();
		dimAnim.stop();
		minimizeAnim.stop();
	}

	qreal CompactBannerWidth() const
	{
		const int w = width();
		const int h = height();
		const int iconSize = qMax(34, qRound(h * 0.42));
		const int iconLeftMargin = qMax(14, qRound(w * 0.04)) + 2;
		return static_cast<qreal>(stripeWidth + iconLeftMargin + iconSize + iconLeftMargin);
	}

	void UpdateGeometryFromScreen()
	{
		QScreen *screen = nullptr;
		if (!targetScreenName.isEmpty()) {
			for (QScreen *s : QApplication::screens()) {
				if (s->name() == targetScreenName) {
					screen = s;
					break;
				}
			}
		}
		if (!screen)
			screen = QApplication::primaryScreen();
		if (!screen)
			return;
		QRect scr = screen->geometry();
		const int w = qMax(320, qRound(scr.width() / 6.4));
		const int h = qMax(88, qRound(scr.height() / 12.0));
		stripeWidth = qMax(6, qRound(w / 38.0) - 2);

		const bool isLeft = (corner == 1 || corner == 3);
		const bool isBottom = (corner == 2 || corner == 3);
		const int marginY = qRound(scr.height() * 0.12);
		const int x = isLeft ? scr.x() : (scr.x() + scr.width() - w);
		const int y = isBottom ? (scr.y() + scr.height() - h - marginY - stackOffset)
				       : (scr.y() + marginY + stackOffset);
		setGeometry(x, y, w, h);
	}

	QString title;
	QString subtitle;
	QColor accentColor = QColor("#76B900");
	IconKind iconKind = IconKind::Clapperboard;
	int autoHideMs = 2500;
	int stripeWidth = 10;
	QString targetScreenName;
	int corner = 0;
	qreal pauseTargetOpacity = 0.50;
	bool minimizeOnStandby = false;
	int stackOffset = 0;

	qreal accentWidth = 0.0;
	qreal bodyWidth = 0.0;
	qreal textProgress = 0.0;
	qreal bannerOpacity = 1.0;
	qreal minimizeProgress = 0.0;
	Phase phase = Phase::Hidden;

	QVariantAnimation accentAnim;
	QVariantAnimation bodyAnim;
	QVariantAnimation textAnim;
	QVariantAnimation dimAnim;
	QVariantAnimation minimizeAnim;
	QTimer holdTimer;
	QTimer dimTimer;
	QTimer stageTimer;
};

class StatusIndicatorWidget : public QWidget {
public:
	struct Entry {
		NotifyIconKind kind;
		QColor color;
	};

	explicit StatusIndicatorWidget(const QString &windowTitle)
		: QWidget(nullptr, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool |
					   Qt::WindowTransparentForInput | Qt::WindowDoesNotAcceptFocus)
	{
		setWindowTitle(windowTitle);
		setAttribute(Qt::WA_TranslucentBackground);
		setAttribute(Qt::WA_ShowWithoutActivating);
		setAttribute(Qt::WA_TransparentForMouseEvents);

		topmostTimer.setInterval(1500);
		connect(&topmostTimer, &QTimer::timeout, this, [this]() {
			if (!isVisible())
				return;
#ifdef _WIN32
			if (HWND hwnd = reinterpret_cast<HWND>(winId())) {
				SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
					     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
			}
#endif
		});
	}

	void UpdateState(const RecNotifyConfig &cfg, bool recActive, bool recPaused, bool replayActive,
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
			topmostTimer.stop();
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
		show();
		raise();
		if (!topmostTimer.isActive())
			topmostTimer.start();
#ifdef _WIN32
		if (HWND hwnd = reinterpret_cast<HWND>(winId())) {
			SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0,
				     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
		}
#endif
		update();
	}

protected:
	void paintEvent(QPaintEvent *) override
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

	void showEvent(QShowEvent *e) override
	{
		QWidget::showEvent(e);
#ifdef _WIN32
		HWND hwnd = reinterpret_cast<HWND>(winId());
		if (hwnd) {
			SetWindowDisplayAffinity(hwnd, WDA_EXCLUDEFROMCAPTURE);
			LONG_PTR ex = GetWindowLongPtr(hwnd, GWL_EXSTYLE);
			SetWindowLongPtr(hwnd, GWL_EXSTYLE,
					 ex | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW);
		}
#endif
	}

private:
	QList<Entry> entries;
	QTimer topmostTimer;
	int tileSize = 26;
	int spacing = 5;
	qreal opacity = 0.55;
};

RecNotifyController::RecNotifyController(QObject *parent) : QObject(parent)
{
	toastBanner = std::make_unique<NotifyBannerWidget>("OBS Rec Notify Toast");
	pausedBanner = std::make_unique<NotifyBannerWidget>("OBS Rec Notify Paused");
	statusIndicator = std::make_unique<StatusIndicatorWidget>("OBS Rec Notify Status");
}

RecNotifyController::~RecNotifyController()
{
	if (toastBanner)
		toastBanner->HideImmediately();
	if (pausedBanner)
		pausedBanner->HideImmediately();
	if (statusIndicator)
		statusIndicator->hide();
}

void RecNotifyController::SetConfigPath(const QString &path)
{
	configPath = path;
	LoadConfig();
	UpdateStatusIndicator();
}

void RecNotifyController::UpdateStatusIndicator()
{
	if (!statusIndicator)
		return;
	const bool rec = obs_frontend_recording_active();
	const bool paused = rec && obs_frontend_recording_paused();
	const bool replay = obs_frontend_replay_buffer_active() || restartingReplay;
	const bool stream = obs_frontend_streaming_active();
	statusIndicator->UpdateState(config, rec, paused, replay, stream);
}

void RecNotifyController::LoadConfig()
{
	if (configPath.isEmpty())
		return;
	QFile f(configPath);
	if (!f.open(QIODevice::ReadOnly))
		return;
	QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
	if (obj.contains("screenName"))
		config.screenName = obj["screenName"].toString();
	if (obj.contains("corner"))
		config.corner = qBound(0, obj["corner"].toInt(0), 3);
	if (obj.contains("durationMs"))
		config.durationMs = qBound(1000, obj["durationMs"].toInt(2500), 10000);
	if (obj.contains("keepPausedVisible"))
		config.keepPausedVisible = obj["keepPausedVisible"].toBool(true);
	if (obj.contains("minimizePaused"))
		config.minimizePaused = obj["minimizePaused"].toBool(false);
	if (obj.contains("pauseOpacityPct"))
		config.pauseOpacityPct = qBound(10, obj["pauseOpacityPct"].toInt(50), 100);
	if (obj.contains("instantReplayFix"))
		config.instantReplayFix = obj["instantReplayFix"].toBool(false);
	if (obj.contains("showStatusIndicator"))
		config.showStatusIndicator = obj["showStatusIndicator"].toBool(true);
	if (obj.contains("indicatorCorner"))
		config.indicatorCorner = qBound(0, obj["indicatorCorner"].toInt(2), 3);
	if (obj.contains("indicatorOpacityPct"))
		config.indicatorOpacityPct = qBound(15, obj["indicatorOpacityPct"].toInt(55), 100);

	config.showRecStarted = obj["showRecStarted"].toBool(true);
	config.showRecPaused = obj["showRecPaused"].toBool(true);
	config.showRecSaved = obj["showRecSaved"].toBool(true);
	config.showReplayStarted = obj["showReplayStarted"].toBool(true);
	config.showReplayStopped = obj["showReplayStopped"].toBool(true);
	config.showReplaySaved = obj["showReplaySaved"].toBool(true);
	config.showStreamStarted = obj["showStreamStarted"].toBool(true);
	config.showStreamEnded = obj["showStreamEnded"].toBool(true);
}

void RecNotifyController::SaveConfig() const
{
	if (configPath.isEmpty())
		return;
	QDir().mkpath(QFileInfo(configPath).absolutePath());
	QJsonObject obj;
	obj["screenName"] = config.screenName;
	obj["corner"] = config.corner;
	obj["durationMs"] = config.durationMs;
	obj["keepPausedVisible"] = config.keepPausedVisible;
	obj["minimizePaused"] = config.minimizePaused;
	obj["pauseOpacityPct"] = config.pauseOpacityPct;
	obj["instantReplayFix"] = config.instantReplayFix;
	obj["showStatusIndicator"] = config.showStatusIndicator;
	obj["indicatorCorner"] = config.indicatorCorner;
	obj["indicatorOpacityPct"] = config.indicatorOpacityPct;
	obj["showRecStarted"] = config.showRecStarted;
	obj["showRecPaused"] = config.showRecPaused;
	obj["showRecSaved"] = config.showRecSaved;
	obj["showReplayStarted"] = config.showReplayStarted;
	obj["showReplayStopped"] = config.showReplayStopped;
	obj["showReplaySaved"] = config.showReplaySaved;
	obj["showStreamStarted"] = config.showStreamStarted;
	obj["showStreamEnded"] = config.showStreamEnded;

	QFile f(configPath);
	if (f.open(QIODevice::WriteOnly | QIODevice::Truncate))
		f.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
}

int RecNotifyController::ToastStackOffset() const
{
	if (pausedBanner && pausedBanner->isVisible())
		return pausedBanner->height() + 12;
	return 0;
}

void RecNotifyController::OpenSettingsDialog(QWidget *parent)
{
	QDialog dlg(parent);
	dlg.setWindowTitle("Recording Notifications");
	dlg.setMinimumWidth(680);

	auto *root = new QVBoxLayout(&dlg);
	root->setSizeConstraint(QLayout::SetFixedSize);
	root->setContentsMargins(14, 14, 14, 14);
	root->setSpacing(12);

	auto *columns = new QHBoxLayout();
	columns->setSpacing(12);
	auto *leftCol = new QVBoxLayout();
	leftCol->setSpacing(12);
	auto *rightCol = new QVBoxLayout();
	rightCol->setSpacing(12);
	columns->addLayout(leftCol, 1);
	columns->addLayout(rightCol, 1);
	root->addLayout(columns);

	// Display group
	auto *displayBox = new QGroupBox("Display", &dlg);
	auto *displayForm = new QFormLayout(displayBox);
	displayForm->setContentsMargins(12, 12, 12, 12);
	displayForm->setSpacing(8);

	auto *monitorCombo = new QComboBox(displayBox);
	monitorCombo->addItem("Primary Monitor", QString());
	int selectedMon = 0;
	const QList<QScreen *> screens = QApplication::screens();
	for (int i = 0; i < screens.size(); i++) {
		QScreen *s = screens[i];
		QRect g = s->geometry();
		QString label = QString("%1 (%2x%3)").arg(s->name()).arg(g.width()).arg(g.height());
		monitorCombo->addItem(label, s->name());
		if (!config.screenName.isEmpty() && s->name() == config.screenName)
			selectedMon = i + 1;
	}
	monitorCombo->setCurrentIndex(selectedMon);
	displayForm->addRow("Monitor:", monitorCombo);

	auto *cornerCombo = new QComboBox(displayBox);
	cornerCombo->addItem("Top Right", 0);
	cornerCombo->addItem("Top Left", 1);
	cornerCombo->addItem("Bottom Right", 2);
	cornerCombo->addItem("Bottom Left", 3);
	cornerCombo->setCurrentIndex(qBound(0, config.corner, 3));
	displayForm->addRow("Position:", cornerCombo);

	auto *durationSpin = new QDoubleSpinBox(displayBox);
	durationSpin->setRange(1.0, 10.0);
	durationSpin->setSingleStep(0.1);
	durationSpin->setDecimals(1);
	durationSpin->setSuffix(" s");
	durationSpin->setValue(config.durationMs / 1000.0);
	displayForm->addRow("Display Duration:", durationSpin);

	leftCol->addWidget(displayBox);

	// Paused Banner group
	auto *pauseBox = new QGroupBox("Paused Banner", &dlg);
	auto *pauseLayout = new QVBoxLayout(pauseBox);
	pauseLayout->setContentsMargins(12, 12, 12, 12);
	pauseLayout->setSpacing(8);

	auto *keepPausedCheck = new QCheckBox("Keep \"Recording Paused\" on screen until resumed", pauseBox);
	keepPausedCheck->setChecked(config.keepPausedVisible);
	pauseLayout->addWidget(keepPausedCheck);

	auto *minimizePausedCheck = new QCheckBox("Minimize to icon on standby", pauseBox);
	minimizePausedCheck->setChecked(config.minimizePaused);
	minimizePausedCheck->setToolTip(
		"<div style='font-size: 10.5pt; width: 300px; line-height: 1.35;'>"
		"Slides the paused banner toward the screen edge on standby, hiding the text and "
		"leaving only the pause icon visible so it takes up less screen space.</div>");
	pauseLayout->addWidget(minimizePausedCheck);

	auto *opacityRow = new QHBoxLayout();
	auto *opacityLabel = new QLabel("Standby Opacity:", pauseBox);
	auto *opacitySlider = new QSlider(Qt::Horizontal, pauseBox);
	opacitySlider->setRange(10, 100);
	opacitySlider->setValue(config.pauseOpacityPct);
	auto *opacityVal = new QLabel(QString("%1%").arg(config.pauseOpacityPct), pauseBox);
	opacityVal->setMinimumWidth(38);
	opacityVal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
	connect(opacitySlider, &QSlider::valueChanged, opacityVal,
		[opacityVal](int v) { opacityVal->setText(QString("%1%").arg(v)); });
	opacityRow->addWidget(opacityLabel);
	opacityRow->addWidget(opacitySlider, 1);
	opacityRow->addWidget(opacityVal);
	pauseLayout->addLayout(opacityRow);

	auto updatePauseControls = [minimizePausedCheck, opacityLabel, opacitySlider, opacityVal](bool enabled) {
		minimizePausedCheck->setEnabled(enabled);
		opacityLabel->setEnabled(enabled);
		opacitySlider->setEnabled(enabled);
		opacityVal->setEnabled(enabled);
	};
	updatePauseControls(config.keepPausedVisible);
	connect(keepPausedCheck, &QCheckBox::toggled, &dlg, updatePauseControls);

	leftCol->addWidget(pauseBox);

	// Notifications group (2-column grid of all 8 individual events)
	auto *eventsBox = new QGroupBox("Notifications", &dlg);
	auto *grid = new QGridLayout(eventsBox);
	grid->setContentsMargins(12, 12, 12, 12);
	grid->setHorizontalSpacing(24);
	grid->setVerticalSpacing(6);

	auto *recStartCheck = new QCheckBox("Recording Started", eventsBox);
	auto *recPauseCheck = new QCheckBox("Recording Paused", eventsBox);
	auto *recSavedCheck = new QCheckBox("Recording Saved", eventsBox);
	auto *replaySavedCheck = new QCheckBox("Replay Saved", eventsBox);
	auto *replayStartCheck = new QCheckBox("Replay Buffer Started", eventsBox);
	auto *replayStopCheck = new QCheckBox("Replay Buffer Stopped", eventsBox);
	auto *streamStartCheck = new QCheckBox("Stream Started", eventsBox);
	auto *streamEndCheck = new QCheckBox("Stream Ended", eventsBox);

	recStartCheck->setChecked(config.showRecStarted);
	recPauseCheck->setChecked(config.showRecPaused);
	recSavedCheck->setChecked(config.showRecSaved);
	replaySavedCheck->setChecked(config.showReplaySaved);
	replayStartCheck->setChecked(config.showReplayStarted);
	replayStopCheck->setChecked(config.showReplayStopped);
	streamStartCheck->setChecked(config.showStreamStarted);
	streamEndCheck->setChecked(config.showStreamEnded);

	grid->addWidget(recStartCheck, 0, 0);
	grid->addWidget(recPauseCheck, 1, 0);
	grid->addWidget(recSavedCheck, 2, 0);
	grid->addWidget(replaySavedCheck, 3, 0);
	grid->addWidget(replayStartCheck, 0, 1);
	grid->addWidget(replayStopCheck, 1, 1);
	grid->addWidget(streamStartCheck, 2, 1);
	grid->addWidget(streamEndCheck, 3, 1);

	rightCol->addWidget(eventsBox);

	auto *replayBox = new QGroupBox("Replay Buffer", &dlg);
	auto *replayLayout = new QVBoxLayout(replayBox);
	replayLayout->setContentsMargins(12, 12, 12, 12);
	auto *replayFixCheck = new QCheckBox("Instant Replay Fix", replayBox);
	replayFixCheck->setChecked(config.instantReplayFix);
	replayFixCheck->setToolTip(
		"<div style='font-size: 10.5pt; width: 300px; line-height: 1.35;'>"
		"Automatically restarts the Replay Buffer right after saving a clip to clear buffered "
		"footage and prevent overlapping duplicates (brief ~1s restart gap).</div>");
	replayLayout->addWidget(replayFixCheck);
	leftCol->addWidget(replayBox);
	leftCol->addStretch(1);

	// Status Indicator group (small ShadowPlay-style corner icons)
	auto *indBox = new QGroupBox("Status Indicator", &dlg);
	auto *indLayout = new QVBoxLayout(indBox);
	indLayout->setContentsMargins(12, 12, 12, 12);
	indLayout->setSpacing(8);

	auto *indEnableCheck = new QCheckBox("Show corner status icons when active", indBox);
	indEnableCheck->setChecked(config.showStatusIndicator);
	indEnableCheck->setToolTip(
		"<div style='font-size: 10.5pt; width: 300px; line-height: 1.35;'>"
		"Displays small translucent corner icons while Recording, Replay Buffer, or Streaming "
		"is active (click-through and hidden from OBS recordings).</div>");
	indLayout->addWidget(indEnableCheck);

	auto *indPosRow = new QHBoxLayout();
	auto *indPosLabel = new QLabel("Position:", indBox);
	auto *indCornerCombo = new QComboBox(indBox);
	indCornerCombo->addItem("Top Right", 0);
	indCornerCombo->addItem("Top Left", 1);
	indCornerCombo->addItem("Bottom Right", 2);
	indCornerCombo->addItem("Bottom Left", 3);
	indCornerCombo->setCurrentIndex(qBound(0, config.indicatorCorner, 3));
	indPosRow->addWidget(indPosLabel);
	indPosRow->addWidget(indCornerCombo, 1);
	indLayout->addLayout(indPosRow);

	auto *indOpRow = new QHBoxLayout();
	auto *indOpLabel = new QLabel("Opacity:", indBox);
	auto *indOpSlider = new QSlider(Qt::Horizontal, indBox);
	indOpSlider->setRange(15, 100);
	indOpSlider->setValue(config.indicatorOpacityPct);
	auto *indOpVal = new QLabel(QString("%1%").arg(config.indicatorOpacityPct), indBox);
	indOpVal->setMinimumWidth(38);
	indOpVal->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
	connect(indOpSlider, &QSlider::valueChanged, indOpVal,
		[indOpVal](int v) { indOpVal->setText(QString("%1%").arg(v)); });
	indOpRow->addWidget(indOpLabel);
	indOpRow->addWidget(indOpSlider, 1);
	indOpRow->addWidget(indOpVal);
	indLayout->addLayout(indOpRow);

	auto updateIndControls = [indPosLabel, indCornerCombo, indOpLabel, indOpSlider, indOpVal](bool enabled) {
		indPosLabel->setEnabled(enabled);
		indCornerCombo->setEnabled(enabled);
		indOpLabel->setEnabled(enabled);
		indOpSlider->setEnabled(enabled);
		indOpVal->setEnabled(enabled);
	};
	updateIndControls(config.showStatusIndicator);
	connect(indEnableCheck, &QCheckBox::toggled, &dlg, updateIndControls);
	rightCol->addWidget(indBox);
	rightCol->addStretch(1);

	// Bottom buttons
	auto *btnRow = new QHBoxLayout();
	auto *resetBtn = new QPushButton("Reset Defaults", &dlg);
	auto *testBtn = new QPushButton("Test", &dlg);
	auto *okBtn = new QPushButton("OK", &dlg);
	auto *cancelBtn = new QPushButton("Cancel", &dlg);
	okBtn->setDefault(true);

	btnRow->addWidget(resetBtn);
	btnRow->addStretch(1);
	btnRow->addWidget(testBtn);
	btnRow->addWidget(okBtn);
	btnRow->addWidget(cancelBtn);
	root->addLayout(btnRow);

	connect(resetBtn, &QPushButton::clicked, &dlg, [&]() {
		monitorCombo->setCurrentIndex(0);
		cornerCombo->setCurrentIndex(0);
		durationSpin->setValue(2.5);
		keepPausedCheck->setChecked(true);
		minimizePausedCheck->setChecked(false);
		opacitySlider->setValue(50);
		recStartCheck->setChecked(true);
		recPauseCheck->setChecked(true);
		recSavedCheck->setChecked(true);
		replaySavedCheck->setChecked(true);
		replayStartCheck->setChecked(true);
		replayStopCheck->setChecked(true);
		streamStartCheck->setChecked(true);
		streamEndCheck->setChecked(true);
		replayFixCheck->setChecked(false);
		indEnableCheck->setChecked(true);
		indCornerCombo->setCurrentIndex(2);
		indOpSlider->setValue(55);
	});

	connect(testBtn, &QPushButton::clicked, &dlg, [&]() {
		RecNotifyConfig preview;
		preview.screenName = monitorCombo->currentData().toString();
		preview.corner = cornerCombo->currentData().toInt();
		preview.pauseOpacityPct = opacitySlider->value();
		preview.showStatusIndicator = indEnableCheck->isChecked();
		preview.indicatorCorner = indCornerCombo->currentData().toInt();
		preview.indicatorOpacityPct = indOpSlider->value();
		const int durMs = qRound(durationSpin->value() * 1000.0);
		toastBanner->ApplyLayout(preview, ToastStackOffset());
		toastBanner->ShowBanner("Recording Started", "", QColor("#E53935"),
					NotifyBannerWidget::IconKind::RecordStart, durMs);
		if (preview.showStatusIndicator && statusIndicator) {
			statusIndicator->UpdateState(preview, true, false, true, false);
			QTimer::singleShot(durMs + 500, this, [this]() { UpdateStatusIndicator(); });
		}
	});

	connect(okBtn, &QPushButton::clicked, &dlg, &QDialog::accept);
	connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);

	if (dlg.exec() == QDialog::Accepted) {
		config.screenName = monitorCombo->currentData().toString();
		config.corner = cornerCombo->currentData().toInt();
		config.durationMs = qRound(durationSpin->value() * 1000.0);
		config.keepPausedVisible = keepPausedCheck->isChecked();
		config.minimizePaused = minimizePausedCheck->isChecked();
		config.pauseOpacityPct = opacitySlider->value();
		config.showRecStarted = recStartCheck->isChecked();
		config.showRecPaused = recPauseCheck->isChecked();
		config.showRecSaved = recSavedCheck->isChecked();
		config.showReplayStarted = replayStartCheck->isChecked();
		config.showReplayStopped = replayStopCheck->isChecked();
		config.showReplaySaved = replaySavedCheck->isChecked();
		config.showStreamStarted = streamStartCheck->isChecked();
		config.showStreamEnded = streamEndCheck->isChecked();
		config.instantReplayFix = replayFixCheck->isChecked();
		config.showStatusIndicator = indEnableCheck->isChecked();
		config.indicatorCorner = indCornerCombo->currentData().toInt();
		config.indicatorOpacityPct = indOpSlider->value();
		SaveConfig();
		UpdateStatusIndicator();
	}
}

static QString GetLastSavedPath(char *(*getter)())
{
	char *raw = getter();
	if (!raw)
		return {};
	QString path = QString::fromUtf8(raw);
	bfree(raw);
	return path;
}

void RecNotifyController::OnRecordingStarted()
{
	pausedBanner->HideImmediately();
	UpdateStatusIndicator();
	if (!config.showRecStarted)
		return;
	toastBanner->ApplyLayout(config, 0);
	toastBanner->ShowBanner("Recording Started", "", QColor("#E53935"),
				NotifyBannerWidget::IconKind::RecordStart, config.durationMs);
}

void RecNotifyController::OnRecordingPaused()
{
	toastBanner->HideImmediately();
	UpdateStatusIndicator();
	if (!config.showRecPaused)
		return;
	if (config.keepPausedVisible) {
		pausedBanner->ApplyLayout(config, 0);
		pausedBanner->ShowBanner("Recording Paused", "", QColor("#FFB300"),
					 NotifyBannerWidget::IconKind::Pause, 0);
	} else {
		toastBanner->ApplyLayout(config, 0);
		toastBanner->ShowBanner("Recording Paused", "", QColor("#FFB300"),
					NotifyBannerWidget::IconKind::Pause, config.durationMs);
	}
}

void RecNotifyController::OnRecordingUnpaused()
{
	pausedBanner->AnimateOut();
	UpdateStatusIndicator();
}

void RecNotifyController::OnRecordingStopped()
{
	pausedBanner->HideImmediately();
	UpdateStatusIndicator();
	if (!config.showRecSaved)
		return;
	const QString path = GetLastSavedPath(obs_frontend_get_last_recording);
	toastBanner->ApplyLayout(config, 0);
	toastBanner->ShowBanner("Recording Saved", path, QColor("#76B900"),
				NotifyBannerWidget::IconKind::Clapperboard, config.durationMs);
}

void RecNotifyController::OnReplayBufferStarted()
{
	if (restartingReplay) {
		restartingReplay = false;
		UpdateStatusIndicator();
		return;
	}
	UpdateStatusIndicator();
	if (!config.showReplayStarted)
		return;
	toastBanner->ApplyLayout(config, ToastStackOffset());
	toastBanner->ShowBanner("Replay Buffer Started", "", QColor("#0096FF"),
				NotifyBannerWidget::IconKind::Replay, config.durationMs);
}

void RecNotifyController::OnReplayBufferStopped()
{
	if (restartingReplay) {
		QTimer::singleShot(100, this, []() { obs_frontend_replay_buffer_start(); });
		return;
	}
	UpdateStatusIndicator();
	if (!config.showReplayStopped)
		return;
	toastBanner->ApplyLayout(config, ToastStackOffset());
	toastBanner->ShowBanner("Replay Buffer Stopped", "", QColor("#A3B8C2"),
				NotifyBannerWidget::IconKind::Replay, config.durationMs);
}

void RecNotifyController::OnReplayBufferSaved()
{
	if (config.showReplaySaved) {
		const QString path = GetLastSavedPath(obs_frontend_get_last_replay);
		toastBanner->ApplyLayout(config, ToastStackOffset());
		toastBanner->ShowBanner("Replay Saved", path, QColor("#76B900"),
					NotifyBannerWidget::IconKind::Replay, config.durationMs);
	}
	if (config.instantReplayFix && !restartingReplay) {
		restartingReplay = true;
		QTimer::singleShot(3000, this, [this]() {
			restartingReplay = false;
			UpdateStatusIndicator();
		});
		obs_frontend_replay_buffer_stop();
	}
}

void RecNotifyController::OnStreamingStarted()
{
	UpdateStatusIndicator();
	if (!config.showStreamStarted)
		return;
	toastBanner->ApplyLayout(config, ToastStackOffset());
	toastBanner->ShowBanner("Stream Started", "", QColor("#9146FF"),
				NotifyBannerWidget::IconKind::Broadcast, config.durationMs);
}

void RecNotifyController::OnStreamingStopped()
{
	UpdateStatusIndicator();
	if (!config.showStreamEnded)
		return;
	toastBanner->ApplyLayout(config, ToastStackOffset());
	toastBanner->ShowBanner("Stream Ended", "", QColor("#A3B8C2"),
				NotifyBannerWidget::IconKind::Broadcast, config.durationMs);
}
