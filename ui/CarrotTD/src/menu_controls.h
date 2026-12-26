#pragma once

#include <QPushButton>
#include <functional>

#if defined(CARROTTD_HAVE_MULTIMEDIA)
#include <QSoundEffect>
#endif

class QDialog;

enum class MenuIcon { Settings, Guide, Exit, Close, LeftMouse, RightMouse };

class MenuIconButton final : public QPushButton {
public:
    MenuIconButton(MenuIcon icon, const QString& label, QWidget* parent);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    MenuIcon icon;
};

struct GamePreferences {
    int music = 65;
    int effects = 80;
    bool fullScreen = false;
};

GamePreferences loadGamePreferences();
void saveGamePreferences(const GamePreferences& preferences);
QDialog* createSettingsDialog(QWidget* parent, const GamePreferences& preferences,
                              const std::function<void(GamePreferences)>& apply);
QDialog* createGuideDialog(QWidget* parent);
QDialog* createExitDialog(QWidget* parent);

enum class GameSound { Select, Build, Wave };

class GameAudio {
public:
    explicit GameAudio(bool playbackEnabled);
    ~GameAudio();
    void setVolumes(int music, int effects);
    void play(GameSound sound);

private:
    bool enabled;
#if defined(CARROTTD_HAVE_MULTIMEDIA)
    QSoundEffect music;
    QSoundEffect select;
    QSoundEffect build;
    QSoundEffect wave;
#else
    int musicVolume = 0;
    int effectsVolume = 0;
    bool musicPlaying = false;
#endif
};
