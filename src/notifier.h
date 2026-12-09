#pragma once

#include <QObject>
#include <QString>

// Системное уведомление Linux Mint (как всплывающее уведомление Windows).
// Щелчок по нему открывает редактор; оно остаётся в истории уведомлений.
class Notifier : public QObject {
    Q_OBJECT
public:
    explicit Notifier(QObject *parent = nullptr);
    ~Notifier() override;
    bool show(const QString &title, const QString &body);
    bool onScreen() const { return m_id != 0 && m_onScreen; }

signals:
    void activated();
    void finished();  // уведомление ушло с экрана

private slots:
    void onAction(uint id, const QString &key);
    void onClosed(uint id, uint reason);

private:
    uint m_id = 0;
    bool m_onScreen = false;
};
