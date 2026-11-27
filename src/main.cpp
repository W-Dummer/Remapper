#include <SDL3/SDL.h>

#include <QApplication>
#include <QComboBox>
#include <QFontDatabase>
#include <QGroupBox>
#include <QLabel>
#include <QMainWindow>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTimer>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QWidget>
#include <QStringList>

class RemapperWindow final : public QMainWindow {
public:
    RemapperWindow() {
        setWindowTitle("Remapper");
        resize(900, 650);

        auto *central = new QWidget(this);
        auto *root = new QVBoxLayout(central);

        auto *header = new QLabel("Remapper");
        QFont headingFont = header->font();
        headingFont.setPointSize(22);
        headingFont.setBold(true);
        header->setFont(headingFont);
        root->addWidget(header);

        auto *subtitle = new QLabel(
            "Controller input monitor — connect a gamepad to begin.");
        subtitle->setStyleSheet("color: #888;");
        root->addWidget(subtitle);

        auto *deviceBox = new QGroupBox("Connected controllers");
        auto *deviceLayout = new QHBoxLayout(deviceBox);
        devices = new QComboBox();
        refreshButton = new QPushButton("Refresh");
        deviceLayout->addWidget(devices, 1);
        deviceLayout->addWidget(refreshButton);
        root->addWidget(deviceBox);

        auto *statusBox = new QGroupBox("Device status");
        auto *statusLayout = new QVBoxLayout(statusBox);
        status = new QLabel("Waiting for a controller...");
        sensors = new QLabel("Motion sensors: not detected");
        statusLayout->addWidget(status);
        statusLayout->addWidget(sensors);
        root->addWidget(statusBox);

        auto *inputBox = new QGroupBox("Live inputs");
        auto *inputLayout = new QVBoxLayout(inputBox);
        inputs = new QPlainTextEdit();
        inputs->setReadOnly(true);
        inputs->setLineWrapMode(QPlainTextEdit::NoWrap);
        inputs->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
        inputLayout->addWidget(inputs);
        root->addWidget(inputBox, 1);

        setCentralWidget(central);

        connect(refreshButton, &QPushButton::clicked,
                this, [this]() { refreshDevices(); });
        connect(devices, &QComboBox::currentIndexChanged,
                this, [this](int) { openSelectedDevice(); });

        if (!SDL_Init(SDL_INIT_GAMEPAD | SDL_INIT_SENSOR)) {
            status->setText(
                QString("SDL initialization failed: %1").arg(SDL_GetError()));
        } else {
            sdlReady = true;
            refreshDevices();
            timer = new QTimer(this);
            connect(timer, &QTimer::timeout, this, [this]() { updateInputs(); });
            timer->start(50);
        }
    }

    ~RemapperWindow() override {
        if (timer) timer->stop();
        if (gamepad) SDL_CloseGamepad(gamepad);
        if (sdlReady) SDL_Quit();
    }

private:
    void refreshDevices() {
        if (!sdlReady) return;

        if (gamepad) {
            SDL_CloseGamepad(gamepad);
            gamepad = nullptr;
        }

        devices->blockSignals(true);
        devices->clear();

        int count = 0;
        SDL_JoystickID *gamepadIds = SDL_GetGamepads(&count);
        if (gamepadIds) {
            for (int i = 0; i < count; ++i) {
                const char *name = SDL_GetGamepadNameForID(gamepadIds[i]);
                const QString label = name
                    ? QString::fromUtf8(name)
                    : QString("Controller %1").arg(i + 1);
                devices->addItem(label, QVariant::fromValue<qulonglong>(gamepadIds[i]));
            }
            SDL_free(gamepadIds);
        }

        devices->blockSignals(false);

        if (devices->count() == 0) {
            status->setText("No supported gamepads found.");
            sensors->setText("Motion sensors: not detected");
            inputs->setPlainText(
                "Connect a controller by Bluetooth or USB, then press Refresh.");
            return;
        }

        devices->setCurrentIndex(0);
        openSelectedDevice();
    }

    void openSelectedDevice() {
        if (!sdlReady || devices->currentIndex() < 0) return;

        if (gamepad) {
            SDL_CloseGamepad(gamepad);
            gamepad = nullptr;
        }

        const auto id = static_cast<SDL_JoystickID>(
            devices->currentData().toULongLong());
        gamepad = SDL_OpenGamepad(id);

        if (!gamepad) {
            status->setText(
                QString("Could not open controller: %1").arg(SDL_GetError()));
            return;
        }

        const bool hasGyro = SDL_GamepadHasSensor(gamepad, SDL_SENSOR_GYRO);
        const bool hasAccel = SDL_GamepadHasSensor(gamepad, SDL_SENSOR_ACCEL);

        if (hasGyro) SDL_SetGamepadSensorEnabled(gamepad, SDL_SENSOR_GYRO, true);
        if (hasAccel) SDL_SetGamepadSensorEnabled(gamepad, SDL_SENSOR_ACCEL, true);

        status->setText(QString("Connected: %1").arg(devices->currentText()));
        QStringList available;
        if (hasGyro) available << "Gyroscope";
        if (hasAccel) available << "Accelerometer";
        sensors->setText(available.isEmpty()
            ? "Motion sensors: not reported by SDL for this connection"
            : "Motion sensors: " + available.join(", "));
    }

    void updateInputs() {
        if (!sdlReady) return;

        SDL_PumpEvents();

        // Refresh the device list if controllers have been connected or removed.
        int count = 0;
        SDL_JoystickID *ids = SDL_GetGamepads(&count);
        const int currentCount = ids ? count : 0;
        if (ids) SDL_free(ids);
        if (currentCount != devices->count()) {
            refreshDevices();
        }

        if (!gamepad || !SDL_GamepadConnected(gamepad)) {
            if (gamepad) {
                SDL_CloseGamepad(gamepad);
                gamepad = nullptr;
            }
            status->setText("Controller disconnected. Press Refresh to scan again.");
            return;
        }

        QStringList lines;
        lines << "AXES";
        for (int i = 0; i < SDL_GAMEPAD_AXIS_COUNT; ++i) {
            const auto axis = static_cast<SDL_GamepadAxis>(i);
            const char *name = SDL_GetGamepadStringForAxis(axis);
            const Sint16 value = SDL_GetGamepadAxis(gamepad, axis);
            lines << QString("  %-18s %1").arg(
                name ? QString::fromUtf8(name) : QString("Axis %1").arg(i),
                18, QChar(' ')).arg(value);
        }

        lines << "" << "BUTTONS (held)";
        QStringList held;
        for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; ++i) {
            const auto button = static_cast<SDL_GamepadButton>(i);
            if (SDL_GetGamepadButton(gamepad, button)) {
                const char *name = SDL_GetGamepadStringForButton(button);
                held << (name ? QString::fromUtf8(name)
                              : QString("Button %1").arg(i));
            }
        }
        lines << (held.isEmpty() ? "  (none)" : "  " + held.join(", "));

        float data[3] = {0.0f, 0.0f, 0.0f};
        lines << "" << "MOTION";
        if (SDL_GamepadHasSensor(gamepad, SDL_SENSOR_GYRO) &&
            SDL_GetGamepadSensorData(gamepad, SDL_SENSOR_GYRO, data, 3)) {
            lines << QString("  Gyroscope:       X %1   Y %2   Z %3")
                .arg(data[0], 9, 'f', 4).arg(data[1], 9, 'f', 4)
                .arg(data[2], 9, 'f', 4);
        } else {
            lines << "  Gyroscope:       unavailable";
        }

        if (SDL_GamepadHasSensor(gamepad, SDL_SENSOR_ACCEL) &&
            SDL_GetGamepadSensorData(gamepad, SDL_SENSOR_ACCEL, data, 3)) {
            lines << QString("  Accelerometer:   X %1   Y %2   Z %3")
                .arg(data[0], 9, 'f', 4).arg(data[1], 9, 'f', 4)
                .arg(data[2], 9, 'f', 4);
        } else {
            lines << "  Accelerometer:   unavailable";
        }

        inputs->setPlainText(lines.join("\n"));
    }

    QComboBox *devices = nullptr;
    QPushButton *refreshButton = nullptr;
    QLabel *status = nullptr;
    QLabel *sensors = nullptr;
    QPlainTextEdit *inputs = nullptr;
    QTimer *timer = nullptr;
    SDL_Gamepad *gamepad = nullptr;
    bool sdlReady = false;
};

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    RemapperWindow window;
    window.show();
    return app.exec();
}
