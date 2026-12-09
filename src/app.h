#pragma once

#include <QImage>
#include <QObject>
#include <QPointer>
#include <QVector>

class MainWindow;
class Editor;
class Recorder;
class Notifier;
class VideoWindow;
class QWidget;

// Связывает окна программы: главное окно, выбор области, редактор и запись.
class App : public QObject {
    Q_OBJECT
public:
    App();
    ~App() override;
    void showMain();
    void capture(bool video, bool quick = false);
    bool openFile(const QString &path);
    void showSettingsStandalone();
    void openVideo(const QString &path);

private:
    void onSnipped(const QImage &img);
    void onRegion(const QRect &pixels);
    void onCanceled();
    void restoreOrQuit();
    void maybeQuit();
    void recordingDone(const QString &path);
    Editor *editor();
    bool anyEditorVisible() const;
    void openFileDialog();
    void showSettings();

    MainWindow *m_main = nullptr;
    QList<QPointer<Editor>> m_editors;
    QPointer<VideoWindow> m_videoWin;
    QPointer<Recorder> m_recorder;
    Notifier *m_notifier = nullptr;
    QImage m_lastImage;
    QString m_lastPath;
    bool m_quick = false;
    bool m_waitingClipboard = false;
    QVector<QPointer<QWidget>> m_hidden;
    bool m_busy = false;
    int m_shotWidth = 1;
};
