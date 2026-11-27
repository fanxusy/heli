#include "protocol.h"

#include <QApplication>
#include <QCloseEvent>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QJsonObject>
#include <QLabel>
#include <QLocalSocket>
#include <QMainWindow>
#include <QPushButton>
#include <QScreen>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>

class MainWindow : public QMainWindow {
public:
    MainWindow()
    {
        setWindowTitle("Heli 设备控制");
        setWindowFlags(Qt::Window | Qt::FramelessWindowHint);
        resize(800, 480);
        buildUi();

        connect(&socket_, &QLocalSocket::connected, this, [this]() {
            qInfo("已连接 heli-service");
            connectionLabel_->setText("控制服务：已连接");
            sendCommand("get_status");
        });
        connect(&socket_, &QLocalSocket::disconnected, this, [this]() {
            connectionLabel_->setText("控制服务：未连接，正在重试");
        });
        connect(&socket_, &QLocalSocket::readyRead, this, [this]() {
            receiveBuffer_.append(socket_.readAll());
            QJsonObject message;
            while (heli::protocol::takeMessage(receiveBuffer_, message)) {
                processMessage(message);
            }
        });

        connect(&reconnectTimer_, &QTimer::timeout, this, [this]() {
            if (socket_.state() == QLocalSocket::UnconnectedState) {
                socket_.connectToServer(heli::protocol::kServerName);
            }
        });
        reconnectTimer_.start(1000);
        socket_.connectToServer(heli::protocol::kServerName);
    }

protected:
    void closeEvent(QCloseEvent *event) override
    {
        // Operators stay in the control UI; maintenance is performed over SSH.
        event->ignore();
    }

private:
    QPushButton *button(const QString &text, const QString &command)
    {
        auto *result = new QPushButton(text);
        result->setMinimumHeight(64);
        connect(result, &QPushButton::clicked, this,
                [this, command]() { sendCommand(command); });
        return result;
    }

    void buildUi()
    {
        auto *central = new QWidget;
        auto *root = new QVBoxLayout(central);
        auto *weightGroup = new QGroupBox("称重");
        auto *weightLayout = new QVBoxLayout(weightGroup);
        auto *weightButtons = new QGridLayout;
        auto *controlGroup = new QGroupBox("设备控制");
        auto *controls = new QGridLayout(controlGroup);

        weightLabel_ = new QLabel("0.00 kg");
        weightLabel_->setAlignment(Qt::AlignCenter);
        weightLabel_->setObjectName("weightDisplay");
        weightButtons->addWidget(button("去皮", "tare"), 0, 0);
        weightButtons->addWidget(button("校准", "calibrate"), 0, 1);
        weightLayout->addWidget(weightLabel_);
        weightLayout->addLayout(weightButtons);

        valveAButton_ = button("A桶阀门：关闭", "toggle_valve_a");
        valveBButton_ = button("B桶阀门：关闭", "toggle_valve_b");
        controls->addWidget(valveAButton_, 0, 0);
        controls->addWidget(valveBButton_, 0, 1);
        controls->addWidget(button("电机伸出", "motor_forward"), 1, 0);
        controls->addWidget(button("电机停止", "motor_stop"), 1, 1);
        controls->addWidget(button("电机收回", "motor_reverse"), 1, 2);

        connectionLabel_ = new QLabel("控制服务：正在连接");
        root->addWidget(weightGroup);
        root->addWidget(controlGroup, 1);
        root->addWidget(connectionLabel_);
        setCentralWidget(central);
        setStyleSheet(
            "QWidget { font-size: 18px; }"
            "#weightDisplay { font-size: 36px; font-weight: bold; }"
            "QPushButton { padding: 10px; }"
            "QGroupBox { font-weight: bold; margin-top: 12px; }"
            "QGroupBox::title { subcontrol-origin: margin; left: 12px; }");
    }

    void sendCommand(const QString &command)
    {
        if (socket_.state() != QLocalSocket::ConnectedState) {
            statusBar()->showMessage("控制服务未连接", 3000);
            return;
        }
        socket_.write(heli::protocol::encode(
            {{"type", "command"}, {"id", nextRequestId_++}, {"command", command}}));
    }

    void processMessage(const QJsonObject &message)
    {
        const QString type = message.value("type").toString();
        if (type == "response") {
            statusBar()->showMessage(message.value("message").toString(), 3000);
            return;
        }
        if (type != "status") {
            return;
        }

        weightLabel_->setText(QString::number(message.value("weight").toDouble(), 'f', 2)
                              + " kg");
        valveAButton_->setText(message.value("valve_a").toBool()
                                   ? "A桶阀门：打开" : "A桶阀门：关闭");
        valveBButton_->setText(message.value("valve_b").toBool()
                                   ? "B桶阀门：打开" : "B桶阀门：关闭");
        const QString motor = message.value("motor").toString();
        connectionLabel_->setText("控制服务：已连接　电机状态：" + motor);
    }

    QLocalSocket socket_;
    QTimer reconnectTimer_;
    QByteArray receiveBuffer_;
    int nextRequestId_ = 1;
    QLabel *weightLabel_ = nullptr;
    QLabel *connectionLabel_ = nullptr;
    QPushButton *valveAButton_ = nullptr;
    QPushButton *valveBButton_ = nullptr;
};

int main(int argc, char *argv[])
{
    QApplication application(argc, argv);
    QApplication::setApplicationName("heli-ui");
    MainWindow window;
    // The dedicated X11 session has no window manager to apply fullscreen geometry.
    QScreen *screen = application.primaryScreen();
    if (screen) {
        window.setGeometry(screen->geometry());
        QObject::connect(screen, &QScreen::geometryChanged, &window,
                         [&window](const QRect &geometry) { window.setGeometry(geometry); });
    }
    window.showFullScreen();
    return application.exec();
}
