#include "clientwidget.h"
#include "chatclient.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);

    ClientWidget w;
    ChatClient client;

    // 界面 -> 网络层
    QObject::connect(&w, &ClientWidget::connectRequested, &client, &ChatClient::connectTo);
    QObject::connect(&w, &ClientWidget::disconnectRequested, &client, &ChatClient::disconnectFromServer);
    QObject::connect(&w, &ClientWidget::chatMessage, &client, &ChatClient::sendChat);

    // 网络层 -> 界面
    QObject::connect(&client, &ChatClient::message, &w, &ClientWidget::appendMessage);
    QObject::connect(&client, &ChatClient::userListChanged, &w, &ClientWidget::setUserList);
    QObject::connect(&client, &ChatClient::status, &w, &ClientWidget::setStatus);
    QObject::connect(&client, &ChatClient::selfName, &w, &ClientWidget::setSelfName);

    w.show();
    return a.exec();
}
