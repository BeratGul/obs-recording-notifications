#pragma once

#include "OverlayCommon.hpp"
#include "RecNotifyConfig.hpp"

#include <QTimer>
#include <QVariantAnimation>
#include <QWidget>

#include <functional>

// The animated banner that slides in from a screen edge.
class NotifyBannerWidget : public QWidget {
public:
	explicit NotifyBannerWidget(const QString &windowTitle);

	void SetHiddenCallback(std::function<void()> callback) { onHidden = std::move(callback); }
	void ApplyLayout(const RecNotifyConfig &cfg);

	// holdDurationMs = 0 keeps the banner until AnimateOut(), dimming it after a moment.
	void ShowBanner(const QString &titleText, const QString &subtitleText, const QColor &accent,
			NotifyIconKind icon, int holdDurationMs);

	// Closes twice as fast when another notification is waiting for the spot.
	void AnimateOut(bool forNext = false);
	// Closes to make room for another notification, but lets one that is still opening be read.
	void CloseSoon(int holdMs);
	// Stays for its full time, then closes quickly because another notification is waiting.
	void CloseFastWhenDone();
	void HideImmediately();

protected:
	void paintEvent(QPaintEvent *) override;
	void showEvent(QShowEvent *e) override;

private:
	friend struct RecNotifyTests;

	enum class Phase {
		Hidden,
		Opening,
		Shown,
		Closing,
	};

	void StopAnimations();
	void UpdateGeometryFromScreen();
	int IconSize() const;
	int IconMargin() const;
	qreal CompactBannerWidth() const;

	std::function<void()> onHidden;
	QString title;
	QString subtitle;
	QColor accentColor = QColor("#76B900");
	NotifyIconKind iconKind = NotifyIconKind::Clapperboard;
	int autoHideMs = 2500;
	int stripeWidth = 10;
	QString targetScreenName;
	int corner = 0;
	qreal pauseTargetOpacity = 0.50;
	bool minimizeOnStandby = false;

	qreal accentWidth = 0.0;
	qreal bodyWidth = 0.0;
	qreal textProgress = 0.0;
	qreal bannerOpacity = 1.0;
	qreal minimizeProgress = 0.0;
	Phase phase = Phase::Hidden;
	bool makingRoom = false;

	QVariantAnimation accentAnim;
	QVariantAnimation bodyAnim;
	QVariantAnimation textAnim;
	QVariantAnimation dimAnim;
	QVariantAnimation minimizeAnim;
	QTimer holdTimer;
	QTimer dimTimer;
	QTimer stageTimer;
};
