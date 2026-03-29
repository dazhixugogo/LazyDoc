#ifndef LOGINDIALOG_H
#define LOGINDIALOG_H
#include "Const.h"
#include <QDialog>
namespace Ui {
class LoginDialog;
}

class LoginDialog : public QDialog
{
    Q_OBJECT

public:
    explicit LoginDialog(QWidget *parent = nullptr);
    ~LoginDialog();
    QString getLoggedInUser() const { return m_userName; } // 供外部调用

private slots:
    void on_Login_Btn_clicked();

private:
    Ui::LoginDialog *ui;
    QString m_userName;
};

#endif // LOGINDIALOG_H
