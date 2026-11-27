#include "protocol.h"

#include <QCoreApplication>
#include <QHash>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QTimer>

namespace {

struct DeviceState {
    double weight = 0.0;
    bool valveA = false;
    bool valveB = false;
    QString motor = "stopped";
};

QJsonObject statusMessage(const DeviceState &state)
{
    return {{"type", "status"},
            {"weight", state.weight},
            {"valve_a", state.valveA},
            {"valve_b", state.valveB},
            {"motor", state.motor}};
}

void sendMessage(QLocalSocket *socket, const QJsonObject &message)
{
    socket->write(heli::protocol::encode(message));
}

}  // namespace

int main(int argc, char *argv[])
{
    QCoreApplication application(argc, argv);
    QCoreApplication::setApplicationName("heli-service");

    QLocalServer server;
    QHash<QLocalSocket *, QByteArray> buffers;
    DeviceState state;

    QLocalServer::removeServer(heli::protocol::kServerName);
    if (!server.listen(heli::protocol::kServerName)) {
        qCritical("无法启动控制服务: %s", qPrintable(server.errorString()));
        return 1;
    }

    QObject::connect(&server, &QLocalServer::newConnection, &application, [&]() {
        while (QLocalSocket *socket = server.nextPendingConnection()) {
            qInfo("界面已连接");
            buffers.insert(socket, QByteArray());
            sendMessage(socket, statusMessage(state));

            QObject::connect(socket, &QLocalSocket::readyRead, &application,
                             [socket, &buffers, &state]() {
                QByteArray &buffer = buffers[socket];
                buffer.append(socket->readAll());
                QJsonObject request;
                while (heli::protocol::takeMessage(buffer, request)) {
                    const int id = request.value("id").toInt();
                    const QString command = request.value("command").toString();
                    bool success = true;
                    QString message;

                    if (command == "tare") {
                        state.weight = 0.0;
                        message = "称重已去皮";
                    } else if (command == "calibrate") {
                        message = "校准请求已接收";
                    } else if (command == "toggle_valve_a") {
                        state.valveA = !state.valveA;
                        message = state.valveA ? "A桶阀门已打开" : "A桶阀门已关闭";
                    } else if (command == "toggle_valve_b") {
                        state.valveB = !state.valveB;
                        message = state.valveB ? "B桶阀门已打开" : "B桶阀门已关闭";
                    } else if (command == "motor_forward") {
                        state.motor = "forward";
                        message = "电机正在伸出";
                    } else if (command == "motor_reverse") {
                        state.motor = "reverse";
                        message = "电机正在收回";
                    } else if (command == "motor_stop") {
                        state.motor = "stopped";
                        message = "电机已停止";
                    } else if (command == "get_status") {
                        message = "状态已同步";
                    } else {
                        success = false;
                        message = "未知命令";
                    }

                    sendMessage(socket, {{"type", "response"}, {"id", id},
                                         {"success", success}, {"message", message}});
                    sendMessage(socket, statusMessage(state));
                }
            });
            QObject::connect(socket, &QLocalSocket::disconnected, &application,
                             [socket, &buffers]() {
                qInfo("界面已断开");
                buffers.remove(socket);
                socket->deleteLater();
            });
        }
    });

    qInfo("heli-service 已启动");
    return application.exec();
}
