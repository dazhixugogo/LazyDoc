#include "registerdialog.h"
#include "ui_registerdialog.h"

RegisterDialog::RegisterDialog(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::RegisterDialog)
{
    ui->setupUi(this);
}

RegisterDialog::~RegisterDialog()
{
    delete ui;
}

void RegisterDialog::on_Regist_Button_clicked()
{
    QJsonObject json;
    json["username"] = ui->Username_Edit->text();
    json["password"] = ui->Password_Edit->text();

    // 2. 发送请求 (发往 Ubuntu 网关)
    QUrl url("http://192.168.73.128:8080/register"); // 换成你的虚拟机 IP
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    QNetworkAccessManager *manager = new QNetworkAccessManager(this);
    QNetworkReply *reply = manager->post(request, QJsonDocument(json).toJson());

    // 3. 处理回包
    connect(reply, &QNetworkReply::finished, [=]() {
        if (reply->error() == QNetworkReply::NoError) {
            QMessageBox::information(this, "成功", "注册成功，请返回登录！");
            this->accept(); // 关闭对话框
        } else {
            QMessageBox::warning(this, "失败", "注册失败: " + reply->errorString());
        }
        reply->deleteLater();
    });
}

