#ifndef MAINWINDOW_H
#define MAINWINDOW_H
#include "registerdialog.h"
#include <QMainWindow>
#include "logindialog.h"
#include <QFileSystemWatcher>
#include <QProcess>
#include <QDir>
#include <QTimer>
#include <QCryptographicHash>
#include <QMap>
QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    void setWelcomeUser(const QString &name);

private slots:
    void on_Quit_Login_clicked();
    void onDirectoryChanged(const QString &path); // 文件夹变动回调
    void handleAiResponse(QNetworkReply *reply, QString fileName); // AI结果回调

private:
    Ui::MainWindow *ui;
    Ui::RegisterDialog *registerDig;
    QString m_userName;
    QFileSystemWatcher *m_fileWatcher;
    QString m_watchPath;      // 监控路径
    QStringList m_knownFiles; // 记录已知文件，用来找“新面孔”
    QNetworkAccessManager *m_netManager;
    QFileSystemWatcher    *m_watcher;
    // 记录正在处理中的文件名，防止重复投递
    QSet<QString> m_processingFiles;

    // 记录已处理完毕的文件名（可选，防止瞬间移走又被扫到）
    QSet<QString> m_finishedFiles;
    void processNewFile(const QString &fileName);
    void moveFileToCategory(const QString &fileName, const QString &categoryPath);
    bool isFileStable(const QString &fullPath);
    QMap<QString, QString> m_fileMd5Map;

    // 辅助函数：计算文件的 MD5
    QString calculateFileMd5(const QString &filePath);
};
#endif // MAINWINDOW_H
