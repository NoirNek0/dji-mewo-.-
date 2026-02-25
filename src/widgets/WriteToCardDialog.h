#pragma once
#include <QDialog>
#include <QString>

class QLabel;
class QLineEdit;
class QPushButton;
class QProgressBar;
class QComboBox;
class QProcess;

class WriteToCardDialog : public QDialog {
    Q_OBJECT
public:
    explicit WriteToCardDialog(QWidget* parent = nullptr);

private slots:
    void onBrowseSource();
    void onRefreshCards();
    void onWrite();
    void onTranscodeFinished(int exitCode);
    void onCopyFinished(int exitCode);

private:
    static QStringList detectDjiCards();
    static int         nextIndex(const QString& cardRoot);
    static QString     findFfmpeg();
    static QString     findTemplateLrf(const QString& cardRoot);
    QString            buildDjiName(const QString& cardRoot) const;

    // MP4 box injection (pure C++, no Python)
    static bool injectLrf(const QString& transcodedMp4,
                          const QString& templateLrf,
                          const QString& outputLrf,
                          const QString& sourceVideo,
                          const QString& ffmpeg);

    QLineEdit*    m_srcEdit;
    QComboBox*    m_cardCombo;
    QPushButton*  m_writeBtn;
    QProgressBar* m_progress;
    QLabel*       m_statusLabel;

    QProcess* m_proc      = nullptr;
    QString   m_srcPath;
    QString   m_targetMp4;
    QString   m_targetLrf;
    QString   m_tmpMp4;     // intermediate transcoded file
};
