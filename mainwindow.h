#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QPlainTextEdit>
#include <QWidget>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include "commandparser.h"

class TitleBar;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();
    void readCmd();
    void prompt();
    void newLine();
    void applyRoundedCorners();
    void applyTerminalStyle();
    void applyTitleBar();
    void clampCursor();
    void showHistory(int direction);


protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

#ifdef Q_OS_WIN
protected:
    bool nativeEvent(const QByteArray &eventType, void *message, qintptr *result) override;
#endif

private:
    QPlainTextEdit *terminal;
    QPlainTextEdit *promptArea;
    QWidget *central;
    QVBoxLayout *mainLayout;
    QHBoxLayout *terminalLayout;
    int promptStartPos;
    int currentDeletelim;
    TitleBar *titleBar = nullptr;
    CommandParser* parser;
    QStringList history;
    int historyIndex = 0;

public slots:
    void clear();
    void print(const QString &text, OutputKind kind = OutNormal);
};
#endif // MAINWINDOW_H
