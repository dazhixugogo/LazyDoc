#include "logindialog.h"
#include "ui_logindialog.h"

LoginDialog::LoginDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::LoginDialog)
{
    ui->setupUi(this);
}

LoginDialog::~LoginDialog()
{
    delete ui;
}

void LoginDialog::on_Login_Btn_clicked()
{
    QString user = ui->Username_Edit->text();
    QString pwd = ui->Password_Edit->text();

    if(user.isEmpty() || pwd.isEmpty()) {
        QMessageBox::warning(this, "提示", "请输入用户名和密码");
        return;
    }

    // 1. 构造请求数据
    QJsonObject json;
    json["username"] = user;
    json["password"] = pwd;

    // 2. 发送到网关 (8080 端口)
    QUrl url("http://192.168.73.128:8080/login");
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    QNetworkAccessManager *manager = new QNetworkAccessManager(this);
    QNetworkReply *reply = manager->post(request, QJsonDocument(json).toJson());

    // 3. 接收结果
    connect(reply, &QNetworkReply::finished, [=]() {
     if (reply->error() == QNetworkReply::NoError) {
            QJsonObject res = QJsonDocument::fromJson(reply->readAll()).object();
            if (res["status"].toString() == "success") {
                // --- 关键改动：记录用户名并接受对话框 ---
                this->m_userName = ui->Username_Edit->text(); // 保存一下用户名，后面主界面要用
                this->accept(); // 这会关闭登录框，并发送 QDialog::Accepted 信号
            } else {
                QMessageBox::warning(this, "失败", "用户名或密码错误");
            }
        } else {
            QMessageBox::critical(this,  "失败", "用户名或密码错误" );
        }
        reply->deleteLater();
    });
}

