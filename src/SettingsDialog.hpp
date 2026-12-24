#pragma once

#include "RecNotifyConfig.hpp"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QDoubleSpinBox;
class QGroupBox;
class QHBoxLayout;
class QSlider;

class SettingsDialog : public QDialog {
	Q_OBJECT

public:
	SettingsDialog(const RecNotifyConfig &config, QWidget *parent);

	RecNotifyConfig Config() const;

signals:
	void TestRequested();
	void TestPausedRequested();

private:
	friend struct RecNotifyTests;

	QGroupBox *CreateDisplayGroup();
	QGroupBox *CreatePausedGroup();
	QGroupBox *CreateReplayGroup();
	QGroupBox *CreateEventsGroup();
	QGroupBox *CreateIndicatorGroup();
	QHBoxLayout *CreateButtons();
	void SetControls(const RecNotifyConfig &config);

	QComboBox *monitorCombo;
	QComboBox *cornerCombo;
	QDoubleSpinBox *durationSpin;

	QCheckBox *keepPausedCheck;
	QCheckBox *minimizePausedCheck;
	QSlider *opacitySlider;

	QCheckBox *replayFixCheck;

	QCheckBox *recStartCheck;
	QCheckBox *recPauseCheck;
	QCheckBox *recSavedCheck;
	QCheckBox *replayStartCheck;
	QCheckBox *replayStopCheck;
	QCheckBox *replaySavedCheck;
	QCheckBox *streamStartCheck;
	QCheckBox *streamEndCheck;

	QCheckBox *indEnableCheck;
	QComboBox *indCornerCombo;
	QSlider *indOpSlider;
};
