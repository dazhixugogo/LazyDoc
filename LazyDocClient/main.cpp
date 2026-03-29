#include "mainwindow.h"

#include <QApplication>

int main(int argc, char *argv[])
{
     QApplication a(argc, argv);
    LoginDialog login;
    // 使用 exec() 以模态方式运行登录框
    // 程序会卡在这里，直到你调用了 login.accept() 或 login.reject()
    if (login.exec() == QDialog::Accepted) {
        // 只有登录成功（点了登录且后端返回success），才会进到这里
        QString userName = login.getLoggedInUser();

        // 3. 创建主界面，并把名字“塞”进去
        MainWindow w;
        w.setWelcomeUser(userName);

        w.show();
        return a.exec();
    }
    return 0;
}
