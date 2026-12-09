#pragma once

#include <QAbstractButton>
#include <functional>
#include <QDialog>

// Переключатель-«тумблер», как в параметрах Windows 11.
class ToggleSwitch : public QAbstractButton {
    Q_OBJECT
public:
    explicit ToggleSwitch(QWidget *parent = nullptr);
    QSize sizeHint() const override { return QSize(44, 22); }

protected:
    void paintEvent(QPaintEvent *) override;
    void enterEvent(QEnterEvent *) override;
    void leaveEvent(QEvent *) override;

private:
    bool m_hover = false;
};

// Окно «Параметры» Nova Snip.
class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    explicit SettingsDialog(QWidget *parent = nullptr);

private:
    QWidget *card(const QString &title, const QString &desc, QWidget *control);
};

// Окно «О программе»: название, версия, бесплатная и открытая лицензия.
void showAboutNova(QWidget *parent);
