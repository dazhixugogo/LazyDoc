#include "mainwindow.h"
#include "ui_mainwindow.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    m_netManager = new QNetworkAccessManager(this);
    m_watcher = new QFileSystemWatcher(this);

    // 设置监控路径（建议让用户通过按钮选择，这里先写死测试）
    m_watchPath = "C:/Users/xdz/Desktop";
    QDir().mkpath(m_watchPath); // 确保目录存在

    // 1. 先把文件夹里现有的文件存起来，防止重复处理
    m_knownFiles = QDir(m_watchPath).entryList(QDir::Files);

    // 2. 开启监控
    m_watcher->addPath(m_watchPath);
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, this, &MainWindow::onDirectoryChanged);

    ui->Log_Edit->append("【系统】监控雷达已开启：" + m_watchPath);
}

MainWindow::~MainWindow()
{
    delete ui;
}

void MainWindow::on_Quit_Login_clicked()
{
    qApp->quit();
    QProcess::startDetached(qApp->arguments()[0], qApp->arguments());
}
bool MainWindow::isFileStable(const QString &fullPath) {
    QFile file(fullPath);
    // 尝试以读写模式打开。如果用户正在改名，或者正在下载，这里通常会返回 false
    if (file.open(QIODevice::ReadWrite)) {
        file.close();
        return true;
    }
    return false;
}
void MainWindow::onDirectoryChanged(const QString &path) {
    QDir dir(path);
    QStringList currentFiles = dir.entryList(QDir::Files);

    for (const QString &fileName : currentFiles) {
        // 1. 过滤掉无效文件
        if (fileName.contains("新建") || fileName.startsWith(".")) continue;

        QString fullPath = m_watchPath + "/" + fileName;

        // 2. 核心：计算当前文件的指纹
        QString currentMd5 = calculateFileMd5(fullPath);
        if (currentMd5.isEmpty()) continue; // 文件可能被占用，跳过本次循环

        // 3. 智能判断：
        // 如果指纹库里已经有这个文件的 MD5，且跟现在的一模一样
        // 说明文件虽然触发了修改信号，但内容没变（或者我们刚处理过），直接无视
        if (m_fileMd5Map.contains(fileName) && m_fileMd5Map[fileName] == currentMd5) {
            continue;
        }

        // 4. 如果是新指纹，说明是新文件或者内容被修改了
        ui->Log_Edit->append("【发现新指纹】" + fileName + " (MD5: " + currentMd5.left(8) + "...)");

        // 更新指纹库，防止在 AI 返回前重复投递
        m_fileMd5Map[fileName] = currentMd5;

        // 5. 延迟 1 秒投递给 AI（确保用户保存动作已彻底完成）
        QTimer::singleShot(1000, this, [=]() {
            processNewFile(fileName);
        });
    }
}

void MainWindow::processNewFile(const QString &fileName) {
    QString fullPath = m_watchPath + "/" + fileName;
    if (!QFile::exists(fullPath)) return;
    if (!isFileStable(fullPath)) {
        QTimer::singleShot(2000, this, [=]() { processNewFile(fileName); });
        return;
    }
    QFile file(fullPath);

    // 1. 读取文件摘要（前 500 个字符够 AI 用了）
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) return;
    QString content = QString::fromUtf8(file.read(1000));
    file.close();

    // 2. 构造发给网关的 JSON
    QJsonObject json;
    json["filename"] = fileName;
    json["content"] = content;

    // 3. 发送给网关的 8080 端口
    QUrl url("http://192.168.73.128:8080/analyze");
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");

    QNetworkReply *reply = m_netManager->post(request, QJsonDocument(json).toJson());

    // 4. 关联回调：注意这里要把文件名传进去，否则回来不知道移动谁
    connect(reply, &QNetworkReply::finished, this, [=]() {
        handleAiResponse(reply, fileName);
    });
}
void MainWindow::handleAiResponse(QNetworkReply *reply, QString fileName) {
    if (reply->error() == QNetworkReply::NoError) {
        QJsonObject res = QJsonDocument::fromJson(reply->readAll()).object();
        QString category = res["category"].toString().trimmed(); // 如 "工作/财务/账单"

        if (!category.isEmpty()) {
            moveFileToCategory(fileName, category);
        }
    } else {
        ui->Log_Edit->append("【错误】AI 分析请求失败: " + reply->errorString());
         m_processingFiles.remove(fileName);
    }
    reply->deleteLater();
}

void MainWindow::moveFileToCategory(const QString &fileName, const QString &categoryPath) {
    QString oldPath = m_watchPath + "/" + fileName;
    QString newPath = m_watchPath + "/" + categoryPath + "/" + fileName;

    QDir().mkpath(m_watchPath + "/" + categoryPath);

    if (QFile::rename(oldPath, newPath)) {
        ui->Log_Edit->append("【归档成功】" + fileName);
        // 移动成功后，它自然不在监控文件夹了，不用解锁也没关系
        // 但建议清理一下
        m_processingFiles.remove(fileName);
        m_fileMd5Map.remove(fileName);
    } else {
        ui->Log_Edit->append("【重试】文件锁定中，准备下次归档...");
         m_fileMd5Map.remove(fileName);
        // 如果移动失败，不解锁，让它留在处理表中，或者稍后重试
    }
}
QString MainWindow::calculateFileMd5(const QString &filePath) {
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return ""; // 如果文件被锁定或不存在，返回空
    }

    // 使用 Qt 内置的加密哈希工具
    QCryptographicHash hash(QCryptographicHash::Md5);

    // 为了性能，如果文件很大（比如超过 10MB），可以只读前 1MB
    // 但对于文档类，建议全读以保证准确
    if (file.size() > 10 * 1024 * 1024) {
        hash.addData(file.read(1024 * 1024));
    } else {
        hash.addData(file.readAll());
    }

    file.close();
    return hash.result().toHex(); // 返回十六进制字符串
}
void MainWindow::setWelcomeUser(const QString &name)
{
    this->m_userName = name;
    // 假设你在主界面有个叫 lblWelcome 的标签
    ui->Login_name->setText("欢迎回来，" + name + "！");
    qDebug() << "主界面已收到用户名：" << name;
}
