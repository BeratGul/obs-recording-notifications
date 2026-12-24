#include "NotifyBannerWidget.hpp"

#include <QFont>
#include <QFontMetrics>
#include <QPainter>
#include <QScreen>

NotifyBannerWidget::NotifyBannerWidget(const QString &windowTitle)
{
	InitOverlayWidget(this, windowTitle);

	holdTimer.setSingleShot(true);
	connect(&holdTimer, &QTimer::timeout, this, [this]() { AnimateOut(makingRoom); });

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
			accentAnim.setDuration(380 / (makingRoom ? 2 : 1));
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
			if (onHidden)
				onHidden();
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

void NotifyBannerWidget::ApplyLayout(const RecNotifyConfig &cfg)
{
	targetScreenName = cfg.screenName;
	corner = cfg.corner;
	pauseTargetOpacity = qBound(10, cfg.pauseOpacityPct, 100) / 100.0;
	minimizeOnStandby = cfg.minimizePaused;
}

void NotifyBannerWidget::ShowBanner(const QString &titleText, const QString &subtitleText, const QColor &accent,
		NotifyIconKind icon, int holdDurationMs)
{
	title = titleText;
	subtitle = subtitleText;
	accentColor = accent;
	iconKind = icon;
	autoHideMs = holdDurationMs;

	StopAnimations();
	makingRoom = false;
	UpdateGeometryFromScreen();
	bannerOpacity = 1.0;
	minimizeProgress = 0.0;

	accentWidth = 0.0;
	bodyWidth = 0.0;
	textProgress = 0.0;
	phase = Phase::Opening;

	ShowOverlayOnTop(this);

	accentAnim.setDuration(420);
	accentAnim.setEasingCurve(QEasingCurve::OutCubic);
	accentAnim.setStartValue(0.0);
	accentAnim.setEndValue(static_cast<qreal>(width()));
	accentAnim.start();

	stageTimer.start(160);
}

void NotifyBannerWidget::AnimateOut(bool forNext)
{
	if (!isVisible() || phase == Phase::Hidden)
		return;
	// A close already under way only restarts, from where it is, to speed up.
	if (phase == Phase::Closing && (makingRoom || !forNext))
		return;

	StopAnimations();
	phase = Phase::Closing;
	makingRoom = forNext;
	const int speed = makingRoom ? 2 : 1;

	textAnim.setDuration(160 / speed);
	textAnim.setEasingCurve(QEasingCurve::InQuad);
	textAnim.setStartValue(textProgress);
	textAnim.setEndValue(0.0);
	textAnim.start();

	if (bodyWidth > 1.0) {
		bodyAnim.setDuration(380 / speed);
		bodyAnim.setEasingCurve(QEasingCurve::InOutCubic);
		bodyAnim.setStartValue(bodyWidth);
		bodyAnim.setEndValue(0.0);
		bodyAnim.start();
		stageTimer.start(150 / speed);
	} else {
		accentAnim.setDuration(380 / speed);
		accentAnim.setEasingCurve(QEasingCurve::InCubic);
		accentAnim.setStartValue(accentWidth);
		accentAnim.setEndValue(0.0);
		accentAnim.start();
	}
}

void NotifyBannerWidget::CloseSoon(int holdMs)
{
	if (phase == Phase::Opening) {
		autoHideMs = autoHideMs > 0 ? qMin(autoHideMs, holdMs) : holdMs;
		makingRoom = true;
	} else {
		AnimateOut(true);
	}
}

void NotifyBannerWidget::CloseFastWhenDone()
{
	if (phase == Phase::Closing)
		AnimateOut(true);
	else
		makingRoom = true;
}

void NotifyBannerWidget::HideImmediately()
{
	StopAnimations();
	phase = Phase::Hidden;
	accentWidth = 0.0;
	bodyWidth = 0.0;
	textProgress = 0.0;
	minimizeProgress = 0.0;
	hide();
}

void NotifyBannerWidget::paintEvent(QPaintEvent *)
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
		const int iconSize = IconSize();
		const int iconLeftMargin = IconMargin();
		const int iconTextGap = qMax(14, qRound(w * 0.04));
		const int leftInset = isLeft ? 0 : stripeWidth;
		const int rightInset = isLeft ? stripeWidth : 0;
		const int minShift = (!isLeft && minimizeProgress > 0.001)
					     ? qRound(minimizeProgress * (w - CompactBannerWidth()))
					     : 0;
		const int iconX = leftInset + iconLeftMargin + slideOffset + minShift;
		const int iconY = (h - iconSize) / 2;

		DrawVectorIcon(p, QRectF(iconX, iconY, iconSize, iconSize), accentColor, iconKind);

		const qreal labelAlpha = qBound(0.0, 1.0 - minimizeProgress * 2.2, 1.0);
		if (labelAlpha > 0.01) {
			p.setOpacity(bannerOpacity * textProgress * labelAlpha);
			const int textBaseLeft = leftInset + iconLeftMargin + iconSize + iconTextGap;
			const int contentLeft = textBaseLeft + slideOffset + minShift;
			const int contentWidth = w - textBaseLeft - padX - rightInset;

			// Shrink the title when needed so it is never cut off on narrow monitors.
			int titlePt = qMax(14, h / 6);
			QFont titleFont(ResolveTitleFontFamily(), titlePt);
			titleFont.setWeight(QFont::DemiBold);
			while (titlePt > 8 &&
			       QFontMetrics(titleFont, this).horizontalAdvance(title) > contentWidth)
				titleFont.setPointSize(--titlePt);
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

void NotifyBannerWidget::showEvent(QShowEvent *e)
{
	QWidget::showEvent(e);
	ConfigureOverlayWindow(this);
}

void NotifyBannerWidget::StopAnimations()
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

int NotifyBannerWidget::IconSize() const
{
	return qMax(34, qRound(height() * 0.42));
}

int NotifyBannerWidget::IconMargin() const
{
	return qMax(14, qRound(width() * 0.04)) + 2;
}

qreal NotifyBannerWidget::CompactBannerWidth() const
{
	return static_cast<qreal>(stripeWidth + IconMargin() + IconSize() + IconMargin());
}

void NotifyBannerWidget::UpdateGeometryFromScreen()
{
	const QScreen *screen = ResolveTargetScreen(targetScreenName);
	if (!screen)
		return;
	QRect scr = screen->geometry();
	const int w = qMax(320, qRound(scr.width() / 6.4));
	// Cap the height by the width so portrait monitors keep the banner's proportions.
	const int h = qMax(88, qMin(qRound(scr.height() / 12.0), qRound(w * 0.3)));
	stripeWidth = qMax(6, qRound(w / 38.0) - 2);

	const bool isLeft = (corner == 1 || corner == 3);
	const bool isBottom = (corner == 2 || corner == 3);
	const int marginY = qRound(scr.height() * 0.12);
	const int x = isLeft ? scr.x() : (scr.x() + scr.width() - w);
	const int y = isBottom ? (scr.y() + scr.height() - h - marginY)
			       : (scr.y() + marginY);
	setGeometry(x, y, w, h);
}
