#pragma once

#include "OverlayCommon.hpp"
#include "RecNotifyConfig.hpp"

#include <QList>
#include <QWidget>

// Small corner icons shown while recording, streaming or running the replay buffer.
class StatusIndicatorWidget : public QWidget {
public:
	explicit StatusIndicatorWidget(const QString &windowTitle);

	void UpdateState(const RecNotifyConfig &cfg, bool recActive, bool recPaused, bool replayActive,
			 bool streamActive);

protected:
	void paintEvent(QPaintEvent *) override;
	void showEvent(QShowEvent *e) override;

private:
	struct Entry {
		NotifyIconKind kind;
		QColor color;
	};

	QList<Entry> entries;
	int tileSize = 26;
	int spacing = 5;
	qreal opacity = 0.55;
};
