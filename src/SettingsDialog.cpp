#include "SettingsDialog.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScreen>
#include <QSlider>
#include <QVBoxLayout>

static QString ToolTipText(const char *text)
{
	return QString("<div style='font-size: 10.5pt; width: 300px; line-height: 1.35;'>%1</div>").arg(text);
}

static QComboBox *CreateCornerCombo(QWidget *parent)
{
	auto *combo = new QComboBox(parent);
	combo->addItem("Top Right", 0);
	combo->addItem("Top Left", 1);
	combo->addItem("Bottom Right", 2);
	combo->addItem("Bottom Left", 3);
	return combo;
}

// Adds a "label, slider, value" row that is only enabled while the given checkbox is checked.
static QSlider *AddPercentRow(QVBoxLayout *layout, const QString &text, int minimum, QCheckBox *enabler)
{
	QWidget *parent = enabler->parentWidget();
	auto *row = new QHBoxLayout();
	auto *label = new QLabel(text, parent);
	auto *slider = new QSlider(Qt::Horizontal, parent);
	slider->setRange(minimum, 100);
	auto *value = new QLabel(QString("%1%").arg(slider->value()), parent);
	value->setMinimumWidth(38);
	value->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
	QObject::connect(slider, &QSlider::valueChanged, value,
			 [value](int v) { value->setText(QString("%1%").arg(v)); });
	row->addWidget(label);
	row->addWidget(slider, 1);
	row->addWidget(value);
	layout->addLayout(row);

	for (QWidget *w : {static_cast<QWidget *>(label), static_cast<QWidget *>(slider),
			   static_cast<QWidget *>(value)}) {
		w->setEnabled(enabler->isChecked());
		QObject::connect(enabler, &QCheckBox::toggled, w, &QWidget::setEnabled);
	}
	return slider;
}

SettingsDialog::SettingsDialog(const RecNotifyConfig &config, QWidget *parent) : QDialog(parent)
{
	setWindowTitle("Recording Notifications");
	setMinimumWidth(680);

	auto *root = new QVBoxLayout(this);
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

	leftCol->addWidget(CreateDisplayGroup());
	leftCol->addWidget(CreatePausedGroup());
	leftCol->addWidget(CreateReplayGroup());
	leftCol->addStretch(1);
	rightCol->addWidget(CreateEventsGroup());
	rightCol->addWidget(CreateIndicatorGroup());
	rightCol->addStretch(1);
	root->addLayout(CreateButtons());

	SetControls(config);
}

QGroupBox *SettingsDialog::CreateDisplayGroup()
{
	auto *box = new QGroupBox("Display", this);
	auto *form = new QFormLayout(box);
	form->setContentsMargins(12, 12, 12, 12);
	form->setSpacing(8);

	monitorCombo = new QComboBox(box);
	monitorCombo->addItem("Primary Monitor", QString());
	for (const QScreen *s : QApplication::screens()) {
		const QRect g = s->geometry();
		monitorCombo->addItem(QString("%1 (%2x%3)").arg(s->name()).arg(g.width()).arg(g.height()), s->name());
	}
	form->addRow("Monitor:", monitorCombo);

	cornerCombo = CreateCornerCombo(box);
	form->addRow("Position:", cornerCombo);

	durationSpin = new QDoubleSpinBox(box);
	durationSpin->setRange(1.0, 10.0);
	durationSpin->setSingleStep(0.1);
	durationSpin->setDecimals(1);
	durationSpin->setSuffix(" s");
	form->addRow("Display Duration:", durationSpin);
	return box;
}

QGroupBox *SettingsDialog::CreatePausedGroup()
{
	auto *box = new QGroupBox("Paused Banner", this);
	auto *layout = new QVBoxLayout(box);
	layout->setContentsMargins(12, 12, 12, 12);
	layout->setSpacing(8);

	keepPausedCheck = new QCheckBox("Keep \"Recording Paused\" on screen until resumed", box);
	layout->addWidget(keepPausedCheck);

	minimizePausedCheck = new QCheckBox("Minimize to icon on standby", box);
	minimizePausedCheck->setToolTip(
		ToolTipText("Slides the paused banner toward the screen edge on standby, hiding the text and "
			    "leaving only the pause icon visible so it takes up less screen space."));
	minimizePausedCheck->setEnabled(keepPausedCheck->isChecked());
	connect(keepPausedCheck, &QCheckBox::toggled, minimizePausedCheck, &QWidget::setEnabled);
	layout->addWidget(minimizePausedCheck);

	opacitySlider = AddPercentRow(layout, "Standby Opacity:", 10, keepPausedCheck);
	return box;
}

QGroupBox *SettingsDialog::CreateReplayGroup()
{
	auto *box = new QGroupBox("Replay Buffer", this);
	auto *layout = new QVBoxLayout(box);
	layout->setContentsMargins(12, 12, 12, 12);
	replayFixCheck = new QCheckBox("Instant Replay Fix", box);
	replayFixCheck->setToolTip(
		ToolTipText("Automatically restarts the Replay Buffer right after saving a clip to clear buffered "
			    "footage and prevent overlapping duplicates (brief ~1s restart gap)."));
	layout->addWidget(replayFixCheck);
	return box;
}

QGroupBox *SettingsDialog::CreateEventsGroup()
{
	auto *box = new QGroupBox("Notifications", this);
	auto *grid = new QGridLayout(box);
	grid->setContentsMargins(12, 12, 12, 12);
	grid->setHorizontalSpacing(24);
	grid->setVerticalSpacing(6);

	const auto add = [box, grid](const char *text, int row, int column) {
		auto *check = new QCheckBox(text, box);
		grid->addWidget(check, row, column);
		return check;
	};
	recStartCheck = add("Recording Started", 0, 0);
	recPauseCheck = add("Recording Paused", 1, 0);
	recSavedCheck = add("Recording Saved", 2, 0);
	replaySavedCheck = add("Replay Saved", 3, 0);
	replayStartCheck = add("Replay Buffer Started", 0, 1);
	replayStopCheck = add("Replay Buffer Stopped", 1, 1);
	streamStartCheck = add("Stream Started", 2, 1);
	streamEndCheck = add("Stream Ended", 3, 1);
	return box;
}

QGroupBox *SettingsDialog::CreateIndicatorGroup()
{
	auto *box = new QGroupBox("Status Indicator", this);
	auto *layout = new QVBoxLayout(box);
	layout->setContentsMargins(12, 12, 12, 12);
	layout->setSpacing(8);

	indEnableCheck = new QCheckBox("Show corner status icons when active", box);
	indEnableCheck->setToolTip(
		ToolTipText("Displays small translucent corner icons while Recording, Replay Buffer, or Streaming "
			    "is active (click-through and hidden from OBS recordings)."));
	layout->addWidget(indEnableCheck);

	auto *row = new QHBoxLayout();
	auto *label = new QLabel("Position:", box);
	indCornerCombo = CreateCornerCombo(box);
	row->addWidget(label);
	row->addWidget(indCornerCombo, 1);
	layout->addLayout(row);
	for (QWidget *w : {static_cast<QWidget *>(label), static_cast<QWidget *>(indCornerCombo)}) {
		w->setEnabled(indEnableCheck->isChecked());
		connect(indEnableCheck, &QCheckBox::toggled, w, &QWidget::setEnabled);
	}

	indOpSlider = AddPercentRow(layout, "Opacity:", 15, indEnableCheck);
	return box;
}

QHBoxLayout *SettingsDialog::CreateButtons()
{
	auto *resetBtn = new QPushButton("Reset Defaults", this);
	auto *testBtn = new QPushButton("Test", this);
	auto *testPausedBtn = new QPushButton("Test Paused", this);
	auto *okBtn = new QPushButton("OK", this);
	auto *cancelBtn = new QPushButton("Cancel", this);
	okBtn->setDefault(true);

	auto *row = new QHBoxLayout();
	row->addWidget(resetBtn);
	row->addStretch(1);
	row->addWidget(testBtn);
	row->addWidget(testPausedBtn);
	row->addWidget(okBtn);
	row->addWidget(cancelBtn);

	connect(resetBtn, &QPushButton::clicked, this, [this]() { SetControls(RecNotifyConfig()); });
	connect(testBtn, &QPushButton::clicked, this, &SettingsDialog::TestRequested);
	connect(testPausedBtn, &QPushButton::clicked, this, &SettingsDialog::TestPausedRequested);
	connect(okBtn, &QPushButton::clicked, this, &QDialog::accept);
	connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
	return row;
}

void SettingsDialog::SetControls(const RecNotifyConfig &config)
{
	int monitor = config.screenName.isEmpty() ? 0 : monitorCombo->findData(config.screenName);
	if (monitor < 0) {
		// Keep an unplugged monitor selected so pressing OK does not discard the choice.
		monitorCombo->addItem(QString("%1 (disconnected)").arg(config.screenName), config.screenName);
		monitor = monitorCombo->count() - 1;
	}
	monitorCombo->setCurrentIndex(monitor);
	cornerCombo->setCurrentIndex(cornerCombo->findData(config.corner));
	durationSpin->setValue(config.durationMs / 1000.0);

	keepPausedCheck->setChecked(config.keepPausedVisible);
	minimizePausedCheck->setChecked(config.minimizePaused);
	opacitySlider->setValue(config.pauseOpacityPct);

	replayFixCheck->setChecked(config.instantReplayFix);

	recStartCheck->setChecked(config.showRecStarted);
	recPauseCheck->setChecked(config.showRecPaused);
	recSavedCheck->setChecked(config.showRecSaved);
	replayStartCheck->setChecked(config.showReplayStarted);
	replayStopCheck->setChecked(config.showReplayStopped);
	replaySavedCheck->setChecked(config.showReplaySaved);
	streamStartCheck->setChecked(config.showStreamStarted);
	streamEndCheck->setChecked(config.showStreamEnded);

	indEnableCheck->setChecked(config.showStatusIndicator);
	indCornerCombo->setCurrentIndex(indCornerCombo->findData(config.indicatorCorner));
	indOpSlider->setValue(config.indicatorOpacityPct);
}

RecNotifyConfig SettingsDialog::Config() const
{
	RecNotifyConfig config;
	config.screenName = monitorCombo->currentData().toString();
	config.corner = cornerCombo->currentData().toInt();
	config.durationMs = qRound(durationSpin->value() * 1000.0);

	config.keepPausedVisible = keepPausedCheck->isChecked();
	config.minimizePaused = minimizePausedCheck->isChecked();
	config.pauseOpacityPct = opacitySlider->value();

	config.instantReplayFix = replayFixCheck->isChecked();

	config.showRecStarted = recStartCheck->isChecked();
	config.showRecPaused = recPauseCheck->isChecked();
	config.showRecSaved = recSavedCheck->isChecked();
	config.showReplayStarted = replayStartCheck->isChecked();
	config.showReplayStopped = replayStopCheck->isChecked();
	config.showReplaySaved = replaySavedCheck->isChecked();
	config.showStreamStarted = streamStartCheck->isChecked();
	config.showStreamEnded = streamEndCheck->isChecked();

	config.showStatusIndicator = indEnableCheck->isChecked();
	config.indicatorCorner = indCornerCombo->currentData().toInt();
	config.indicatorOpacityPct = indOpSlider->value();
	return config;
}
