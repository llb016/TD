#include "menu_controls.h"

#include <QCheckBox>
#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QSettings>
#include <QSlider>
#include <QUrl>
#include <QVBoxLayout>

namespace {
void drawIcon(QPainter& painter, MenuIcon icon) {
    painter.setPen(QPen(QColor("#65341d"), 2.3, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.setBrush(Qt::NoBrush);
    switch (icon) {
    case MenuIcon::Settings:
        for (int angle = 0; angle < 360; angle += 45) {
            painter.save();
            painter.rotate(angle);
            painter.drawLine(QPointF(0, -8), QPointF(0, -11));
            painter.restore();
        }
        painter.drawEllipse(QPointF(), 8, 8);
        painter.drawEllipse(QPointF(), 3, 3);
        break;
    case MenuIcon::Guide: {
        QPainterPath question;
        question.moveTo(-4.5, -5.5);
        question.cubicTo(-4, -12, 6, -11, 5, -5);
        question.cubicTo(4, -1.5, 0, -1.5, 0, 2.5);
        painter.drawPath(question);
        painter.drawPoint(QPointF(0, 8));
        break;
    }
    case MenuIcon::Exit:
        painter.drawRoundedRect(QRectF(-9, -10, 12, 20), 1.3, 1.3);
        painter.drawLine(QPointF(-2, 0), QPointF(10, 0));
        painter.drawLine(QPointF(6, -4), QPointF(10, 0));
        painter.drawLine(QPointF(10, 0), QPointF(6, 4));
        break;
    case MenuIcon::Close:
        painter.drawLine(QPointF(-6, -6), QPointF(6, 6));
        painter.drawLine(QPointF(6, -6), QPointF(-6, 6));
        break;
    case MenuIcon::LeftMouse:
    case MenuIcon::RightMouse: {
        QPainterPath body;
        body.addRoundedRect(QRectF(-7, -11, 14, 22), 6, 6);
        painter.save();
        painter.setClipPath(body);
        const int x = icon == MenuIcon::LeftMouse ? -7 : 0;
        painter.fillRect(QRectF(x, -11, 7, 9), QColor("#f6a943"));
        painter.restore();
        painter.drawPath(body);
        painter.drawLine(QPointF(-7, -2), QPointF(7, -2));
        painter.drawLine(QPointF(0, -11), QPointF(0, -2));
        break;
    }
    }
}

void drawMedallion(QPainter& painter, MenuIcon icon, bool hovered=false, bool focused=false) {
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(74, 42, 24, 90));
    painter.drawEllipse(QPointF(0, 2), 22, 22);
    QLinearGradient gold(0, -22, 0, 22);
    gold.setColorAt(0, hovered ? QColor("#fff6cf") : QColor("#ffedac"));
    gold.setColorAt(0.65, QColor("#ffd070"));
    gold.setColorAt(1, QColor("#e69a37"));
    painter.setPen(QPen(QColor("#a96234"), 2));
    painter.setBrush(gold);
    painter.drawEllipse(QPointF(), 21, 21);
    painter.setPen(QPen(QColor("#fff3c4"), 1.5));
    painter.setBrush(Qt::NoBrush);
    painter.drawArc(QRectF(-17, -17, 34, 34), 55 * 16, 83 * 16);
    if (focused) {
        painter.setPen(QPen(QColor("#fff9e5"), 1.5));
        painter.drawEllipse(QPointF(), 18, 18);
    }
    drawIcon(painter, icon);
}

class MouseKey final : public QWidget {
public:
    explicit MouseKey(MenuIcon icon) : icon(icon) {
        setFixedSize(72, 34);
        setAccessibleName(icon == MenuIcon::LeftMouse ? QStringLiteral("鼠标左键")
                                                     : QStringLiteral("鼠标右键"));
    }
protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        QLinearGradient face(0, 0, 0, height());
        face.setColorAt(0, QColor("#fffbed"));
        face.setColorAt(1, QColor("#ffde9a"));
        painter.setPen(QPen(QColor("#d99a4c"), 1));
        painter.setBrush(face);
        painter.drawRoundedRect(QRectF(rect()).adjusted(.5, .5, -.5, -.5), 11, 11);
        painter.translate(rect().center());
        drawIcon(painter, icon);
    }
private:
    MenuIcon icon;
};

class GardenDialog final : public QDialog {
public:
    GardenDialog(QWidget* parent, const QString& name, const QString& title, MenuIcon icon,
                 int dialogWidth)
        : QDialog(parent, Qt::Dialog | Qt::FramelessWindowHint), badge(icon),
          closeButton(new MenuIconButton(MenuIcon::Close, QStringLiteral("关闭弹窗"), this)) {
        setObjectName(name);
        setWindowTitle(title);
        setAccessibleName(title);
        setAttribute(Qt::WA_DeleteOnClose);
        setAttribute(Qt::WA_TranslucentBackground);
        setFixedWidth(dialogWidth);
        setStyleSheet(QStringLiteral(
            "QDialog{background:transparent;}"
            "QLabel{background:transparent;color:#603a28;font:16px 'Microsoft YaHei UI';}"
            "QLabel#controlKey{background:qlineargradient(x1:0,y1:0,x2:0,y2:1,"
            "stop:0 #fffbed,stop:1 #ffde9a);border:1px solid #d99a4c;"
            "border-radius:11px;color:#6b391f;font:bold 15px 'Microsoft YaHei UI';}"
            "QWidget#controlRow{background:#fffaf0;border:1px solid #eed4a4;border-radius:13px;}"
            "QLabel#volumeValue{background:#ffedc0;border:1px solid #eac782;"
            "border-radius:9px;color:#864820;font:bold 15px 'Microsoft YaHei UI';}"
            "QPushButton{color:#69391e;font:bold 16px 'Microsoft YaHei UI';"
            "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #fff7da,stop:1 #ffda91);"
            "border:1px solid #cf9b55;border-bottom:3px solid #c08545;"
            "border-radius:16px;padding:7px 23px;min-height:20px;}"
            "QPushButton:hover{background:#fff0be;}"
            "QPushButton:focus{border-color:#774424;}"
            "QPushButton:pressed{background:#f6ca7d;border-bottom-width:1px;}"
            "QPushButton[primary=\"true\"]{color:#743916;border-color:#d28622;"
            "background:qlineargradient(x1:0,y1:0,x2:0,y2:1,stop:0 #fff086,stop:.5 #ffd44b,stop:1 #ffb52e);}"
            "QPushButton[primary=\"true\"]:hover{background:#ffdf6c;}"
            "QPushButton[primary=\"true\"]:pressed{background:#f7ad27;}"
            "QPushButton[primary=\"true\"]:focus{border-color:#774424;}"
            "QCheckBox{background:transparent;color:#603a28;spacing:10px;}"
            "QCheckBox::indicator{width:18px;height:18px;border:1px solid #b67b44;"
            "border-radius:6px;background:#fffaf0;}"
            "QCheckBox::indicator:checked{background:#8ec647;border:2px solid #527c27;}"
            "QCheckBox:focus{color:#875125;}"
            "QSlider{background:transparent;min-height:28px;}"
            "QSlider::groove:horizontal{height:8px;background:#ead3a6;border-radius:4px;}"
            "QSlider::sub-page:horizontal{"
            "background:qlineargradient(x1:0,y1:0,x2:1,y2:0,stop:0 #ef9e30,stop:1 #ffd65b);"
            "border-radius:4px;}"
            "QSlider::handle:horizontal{background:#ffe17b;border:2px solid #ba7732;"
            "width:17px;margin:-6px 0;border-radius:9px;}"
            "QSlider::handle:horizontal:hover,QSlider::handle:horizontal:focus{background:#fff2a1;}"));

        contents=new QVBoxLayout(this);
        contents->setContentsMargins(31, 96, 31, 29);
        contents->setSpacing(10);
        closeButton->setFixedSize(34, 34);
        closeButton->setObjectName("dismissDialog");
        connect(closeButton, &QPushButton::clicked, this, &QDialog::reject);
    }

    QVBoxLayout* contents;

protected:
    void resizeEvent(QResizeEvent* event) override {
        QDialog::resizeEvent(event);
        closeButton->move(width()-66, 32);
    }

    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QRectF frame=QRectF(rect()).adjusted(8, 7, -8, -12);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(48, 28, 13, 65));
        painter.drawRoundedRect(frame.translated(0, 5), 26, 26);
        QLinearGradient timber(0, frame.top(), 0, frame.bottom());
        timber.setColorAt(0, QColor("#efb068"));
        timber.setColorAt(.38, QColor("#ce8041"));
        timber.setColorAt(1, QColor("#915024"));
        painter.setPen(QPen(QColor("#7e461f"), 2));
        painter.setBrush(timber);
        painter.drawRoundedRect(frame, 26, 26);

        const auto paper=frame.adjusted(8, 8, -8, -8);
        QLinearGradient parchment(0, paper.top(), 0, paper.bottom());
        parchment.setColorAt(0, QColor("#ffedbb"));
        parchment.setColorAt(.34, QColor("#fff8df"));
        parchment.setColorAt(1, QColor("#ffefc9"));
        painter.setPen(QPen(QColor("#f5cb87"), 1.5));
        painter.setBrush(parchment);
        painter.drawRoundedRect(paper, 20, 20);

        const QRectF plaque(22, 20, width()-44., 59);
        QLinearGradient board(0, plaque.top(), 0, plaque.bottom());
        board.setColorAt(0, QColor("#f3ae58"));
        board.setColorAt(.50, QColor("#dfa04f"));
        board.setColorAt(1, QColor("#b7682e"));
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor("#a65e2a"));
        painter.drawRoundedRect(plaque.translated(0, 3), 17, 17);
        painter.setPen(QPen(QColor("#a0612f"), 1.5));
        painter.setBrush(board);
        painter.drawRoundedRect(plaque, 17, 17);
        painter.setPen(QPen(QColor("#ffd98d"), 1.5, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(87, 23), QPointF(width()-42, 23));
        painter.setPen(QPen(QColor(130, 66, 29, 50), 1.0, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(QPointF(91, 67), QPointF(width()*.28, 67));
        painter.drawLine(QPointF(width()*.72, 64), QPointF(width()-87, 64));

        painter.save();
        painter.translate(56, plaque.center().y());
        painter.scale(.87, .87);
        drawMedallion(painter, badge);
        painter.restore();

        const QRectF title(88, plaque.top(), width()-169., plaque.height());
        QFont heading("Microsoft YaHei UI");
        heading.setPixelSize(29);
        heading.setWeight(QFont::Bold);
        painter.setFont(heading);
        painter.setPen(QColor("#81471f"));
        painter.drawText(title.translated(0, 2), Qt::AlignCenter, windowTitle());
        painter.setPen(QColor("#fff0ae"));
        painter.drawText(title, Qt::AlignCenter, windowTitle());
    }

private:
    MenuIcon badge;
    MenuIconButton* closeButton;
};

QPushButton* addDialogButton(QHBoxLayout* row, const QString& name, const QString& title,
                             bool primary = false) {
    auto button = new QPushButton(title);
    button->setObjectName(name);
    button->setProperty("primary", primary);
    button->setAutoDefault(false);
    button->setCursor(Qt::PointingHandCursor);
    row->addWidget(button);
    return button;
}

QHBoxLayout* addControlRow(QVBoxLayout* layout) {
    auto card = new QWidget;
    card->setObjectName("controlRow");
    auto row = new QHBoxLayout(card);
    row->setContentsMargins(10, 6, 12, 6);
    row->setSpacing(12);
    layout->addWidget(card);
    return row;
}

QSlider* addVolumeControl(QVBoxLayout* layout, const QString& name, const QString& title, int value) {
    auto row = addControlRow(layout);
    auto label = new QLabel(title);
    label->setMinimumWidth(80);
    row->addWidget(label);
    auto slider = new QSlider(Qt::Horizontal);
    slider->setObjectName(name);
    slider->setAccessibleName(title);
    slider->setRange(0, 100);
    slider->setValue(value);
    label->setBuddy(slider);
    row->addWidget(slider, 1);
    auto valueLabel = new QLabel(QString::number(value) + '%');
    valueLabel->setObjectName("volumeValue");
    valueLabel->setFixedSize(56, 28);
    valueLabel->setAlignment(Qt::AlignCenter);
    QObject::connect(slider, &QSlider::valueChanged, valueLabel, [valueLabel](int updated) {
        valueLabel->setText(QString::number(updated) + '%');
    });
    row->addWidget(valueLabel);
    return slider;
}
}

MenuIconButton::MenuIconButton(MenuIcon icon, const QString& label, QWidget* parent)
    : QPushButton(parent), icon(icon) {
    setAccessibleName(label);
    setToolTip(label);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::StrongFocus);
}

void MenuIconButton::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const qreal side = qMin(width(), height());
    painter.translate(width() / 2.0, height() / 2.0);
    painter.scale(side / 48, side / 48);
    if (isDown()) painter.translate(0, 1.5);
    drawMedallion(painter, icon, underMouse(), hasFocus());
}

GamePreferences loadGamePreferences() {
    QSettings settings("CarrotTD", "CarrotTD");
    GamePreferences preferences;
    preferences.music = qBound(0, settings.value("audio/music", preferences.music).toInt(), 100);
    preferences.effects = qBound(0, settings.value("audio/effects", preferences.effects).toInt(), 100);
    preferences.fullScreen = settings.value("display/fullScreen", false).toBool();
    return preferences;
}

void saveGamePreferences(const GamePreferences& preferences) {
    QSettings settings("CarrotTD", "CarrotTD");
    settings.setValue("audio/music", preferences.music);
    settings.setValue("audio/effects", preferences.effects);
    settings.setValue("display/fullScreen", preferences.fullScreen);
}

QDialog* createSettingsDialog(QWidget* parent, const GamePreferences& preferences,
                              const std::function<void(GamePreferences)>& apply) {
    auto dialog = new GardenDialog(parent, "settingsDialog", QStringLiteral("游戏设置"),
                                   MenuIcon::Settings, 470);
    auto layout = dialog->contents;
    auto music = addVolumeControl(layout, "musicVolume", QStringLiteral("背景音乐"), preferences.music);
    auto effects = addVolumeControl(layout, "effectsVolume", QStringLiteral("游戏音效"), preferences.effects);
    auto fullScreen = new QCheckBox(QStringLiteral("全屏显示"));
    fullScreen->setObjectName("fullScreen");
    fullScreen->setChecked(preferences.fullScreen);
    auto display = addControlRow(layout);
    display->addWidget(fullScreen, 1);
    auto key = new QLabel(QStringLiteral("F11"));
    key->setObjectName("controlKey");
    key->setAlignment(Qt::AlignCenter);
    key->setFixedSize(56, 28);
    display->addWidget(key);

    auto buttons = new QHBoxLayout;
    buttons->addStretch();
    auto cancel = addDialogButton(buttons, "cancel", QStringLiteral("取消"));
    auto save = addDialogButton(buttons, "applySettings", QStringLiteral("应用"), true);
    save->setDefault(true);
    layout->addSpacing(3);
    layout->addLayout(buttons);
    QObject::connect(cancel, &QPushButton::clicked, dialog, &QDialog::reject);
    QObject::connect(save, &QPushButton::clicked, dialog, [=] {
        apply({music->value(), effects->value(), fullScreen->isChecked()});
        dialog->accept();
    });
    return dialog;
}

QDialog* createGuideDialog(QWidget* parent) {
    auto dialog = new GardenDialog(parent, "guideDialog", QStringLiteral("玩法说明"),
                                   MenuIcon::Guide, 525);
    auto layout = dialog->contents;
    auto intro = new QLabel(QStringLiteral("首页可配置 1 至 3 种炮台。连闯四关，过关选增益。"));
    intro->setWordWrap(true);
    layout->addWidget(intro);
    const auto addRow = [layout](QWidget* key, const QString& explanation) {
        auto row = addControlRow(layout);
        row->addWidget(key);
        auto label = new QLabel(explanation);
        label->setWordWrap(true);
        row->addWidget(label, 1);
    };
    const auto keycap = [](const QString& text) {
        auto label = new QLabel(text);
        label->setObjectName("controlKey");
        label->setFixedSize(72, 34);
        label->setAlignment(Qt::AlignCenter);
        return label;
    };
    addRow(new MouseKey(MenuIcon::LeftMouse),
           QStringLiteral("点空地建塔，点炮台升级或出售。\n点怪物或障碍集火，再点取消。"));
    addRow(new MouseKey(MenuIcon::RightMouse), QStringLiteral("点菜单外任意位置或右键收起菜单。"));
    addRow(keycap(QStringLiteral("空格")), QStringLiteral("暂停或继续对局。"));
    addRow(keycap(QStringLiteral("1·2·3")), QStringLiteral("直接切换为 1、2、3 倍速。"));
    addRow(keycap(QStringLiteral("F11")), QStringLiteral("切换全屏和窗口模式。"));
    addRow(keycap(QStringLiteral("F9")), QStringLiteral("输入跳关指令代码：TD1 / TD2 / TD3 / TD4（GO1 ~ GO4 同效），直接跳到对应关卡；每关满血独立开局。"));
    addRow(keycap(QStringLiteral("失败重试")), QStringLiteral("失守后点「从第 1 波重新开始」，本关从第一波重来；关卡增益全局生效、不会清空，最终关迎战双首领。"));
    auto buttons = new QHBoxLayout;
    buttons->addStretch();
    auto done = addDialogButton(buttons, "closeGuide", QStringLiteral("知道了"), true);
    done->setDefault(true);
    layout->addSpacing(3);
    layout->addLayout(buttons);
    QObject::connect(done, &QPushButton::clicked, dialog, &QDialog::accept);
    return dialog;
}

QDialog* createExitDialog(QWidget* parent) {
    auto dialog = new GardenDialog(parent, "exitDialog", QStringLiteral("退出游戏"),
                                   MenuIcon::Exit, 395);
    auto layout = dialog->contents;
    auto prompt = new QLabel(QStringLiteral("确定要关闭游戏吗？"));
    prompt->setAlignment(Qt::AlignCenter);
    prompt->setMinimumHeight(40);
    layout->addWidget(prompt);
    auto buttons = new QHBoxLayout;
    buttons->addStretch();
    auto cancel = addDialogButton(buttons, "cancelExit", QStringLiteral("返回"));
    auto confirm = addDialogButton(buttons, "confirmExit", QStringLiteral("退出游戏"), true);
    buttons->addStretch();
    cancel->setDefault(true);
    cancel->setFocus();
    layout->addLayout(buttons);
    QObject::connect(cancel, &QPushButton::clicked, dialog, &QDialog::reject);
    QObject::connect(confirm, &QPushButton::clicked, dialog, &QDialog::accept);
    return dialog;
}

#if defined(CARROTTD_HAVE_MULTIMEDIA)
GameAudio::GameAudio(bool playbackEnabled) : enabled(playbackEnabled) {
    if (!enabled) return;
    music.setSource(QUrl("qrc:/audio/garden-theme.wav"));
    music.setLoopCount(QSoundEffect::Infinite);
    select.setSource(QUrl("qrc:/audio/select.wav"));
    build.setSource(QUrl("qrc:/audio/build.wav"));
    wave.setSource(QUrl("qrc:/audio/wave.wav"));
}

GameAudio::~GameAudio() = default;

void GameAudio::setVolumes(int musicVolume, int effectsVolume) {
    if (!enabled) return;
    music.setVolume(musicVolume / 100.0f);
    select.setVolume(effectsVolume / 100.0f);
    build.setVolume(effectsVolume / 100.0f);
    wave.setVolume(effectsVolume / 100.0f);
    if (musicVolume == 0) music.stop();
    else if (!music.isPlaying()) music.play();
}

void GameAudio::play(GameSound sound) {
    if (!enabled || select.volume() == 0) return;
    switch (sound) {
    case GameSound::Select: select.play(); break;
    case GameSound::Build: build.play(); break;
    case GameSound::Wave: wave.play(); break;
    }
}
#else
// 未链接 Qt Multimedia（例如 Qt 6.5 的 MinGW 套件没装该模块）时的后备：
// Windows 上走系统自带的 MCI 播放 qrc 里的 WAV，其它平台静音。
#if defined(Q_OS_WIN)
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <windows.h>
#include <mmsystem.h>

namespace {
const char* const kMusicAlias = "carrottd_music";
const char* const kSelectAlias = "carrottd_select";
const char* const kBuildAlias = "carrottd_build";
const char* const kWaveAlias = "carrottd_wave";

bool mciCommand(const QString& command) {
    return mciSendStringW(reinterpret_cast<LPCWSTR>(command.utf16()), nullptr, 0, nullptr) == 0;
}

QString materializeAudio(const QString& name) {
    const QString dir = QDir(QDir::tempPath()).filePath(QStringLiteral("CarrotTD-audio"));
    QDir().mkpath(dir);
    const QString target = QDir(dir).filePath(name);
    const QString source = QStringLiteral(":/audio/") + name;
    if (!QFile::exists(source)) return {};
    const QFileInfo info(target);
    if (!info.exists() || info.size() != QFileInfo(source).size()) {
        QFile::remove(target);
        if (!QFile::copy(source, target)) return {};
    }
    return QDir::toNativeSeparators(target);
}

bool openAudioAlias(const char* alias, const QString& file) {
    const QString path = materializeAudio(file);
    if (path.isEmpty()) return false;
    return mciCommand(QStringLiteral("open \"%1\" type waveaudio alias %2").arg(path, QString::fromLatin1(alias)));
}

void closeAudio(const char* alias) {
    mciCommand(QStringLiteral("stop %1").arg(QString::fromLatin1(alias)));
    mciCommand(QStringLiteral("close %1").arg(QString::fromLatin1(alias)));
}

void setAliasVolume(const char* alias, int volume) {
    mciCommand(QStringLiteral("setaudio %1 volume to %2").arg(QString::fromLatin1(alias)).arg(volume * 10));
}
}  // namespace
#endif

GameAudio::GameAudio(bool playbackEnabled) : enabled(playbackEnabled) {
#if defined(Q_OS_WIN)
    if (!enabled) return;
    openAudioAlias(kMusicAlias, QStringLiteral("garden-theme.wav"));
    openAudioAlias(kSelectAlias, QStringLiteral("select.wav"));
    openAudioAlias(kBuildAlias, QStringLiteral("build.wav"));
    openAudioAlias(kWaveAlias, QStringLiteral("wave.wav"));
#endif
}

GameAudio::~GameAudio() {
#if defined(Q_OS_WIN)
    if (!enabled) return;
    closeAudio(kMusicAlias);
    closeAudio(kSelectAlias);
    closeAudio(kBuildAlias);
    closeAudio(kWaveAlias);
#endif
}

void GameAudio::setVolumes(int musicVolume, int effectsVolume) {
    if (!enabled) return;
    this->musicVolume = musicVolume;
    this->effectsVolume = effectsVolume;
#if defined(Q_OS_WIN)
    setAliasVolume(kMusicAlias, musicVolume);
    setAliasVolume(kSelectAlias, effectsVolume);
    setAliasVolume(kBuildAlias, effectsVolume);
    setAliasVolume(kWaveAlias, effectsVolume);
    if (musicVolume == 0) {
        mciCommand(QStringLiteral("stop %1").arg(QString::fromLatin1(kMusicAlias)));
        musicPlaying = false;
    } else if (!musicPlaying) {
        mciCommand(QStringLiteral("seek %1 to start").arg(QString::fromLatin1(kMusicAlias)));
        musicPlaying = mciCommand(QStringLiteral("play %1 repeat").arg(QString::fromLatin1(kMusicAlias)));
    }
#endif
}

void GameAudio::play(GameSound sound) {
    if (!enabled || effectsVolume == 0) return;
#if defined(Q_OS_WIN)
    const char* alias = kWaveAlias;
    switch (sound) {
    case GameSound::Select: alias = kSelectAlias; break;
    case GameSound::Build: alias = kBuildAlias; break;
    case GameSound::Wave: alias = kWaveAlias; break;
    }
    mciCommand(QStringLiteral("stop %1").arg(QString::fromLatin1(alias)));
    mciCommand(QStringLiteral("seek %1 to start").arg(QString::fromLatin1(alias)));
    mciCommand(QStringLiteral("play %1").arg(QString::fromLatin1(alias)));
#else
    Q_UNUSED(sound);
#endif
}
#endif
