#include "mainwindow.h"
#include "commandparser.h"
#include <QTextBlock>
#include <QScrollBar>
#include <QTextCharFormat>
#include <QColor>
#include <QFont>
#include <QFontMetrics>
#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>
#endif
#include "titlebar.h"
#include <QAbstractButton>
#include <QCursor>
#include "dbmanager.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    central = new QWidget; // Make a container
    setCentralWidget(central); // Set it as the main area

    terminalLayout = new QHBoxLayout(); // create a layout
    mainLayout = new QVBoxLayout(central);
    promptArea = new QPlainTextEdit(this);
    promptArea->setReadOnly(true);
    terminal = new QPlainTextEdit(this); // create the terminal
    promptArea->setContentsMargins(0,0,0,0);
    terminal->setContentsMargins(0,0,0,0);
    terminalLayout->setSpacing(0);

    mainLayout->setContentsMargins(0, 0, 0, 0);

    terminalLayout->addWidget(promptArea, 3);
    terminalLayout->addWidget(terminal, 29);// add the terminal to the layout

    terminalLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->addLayout(terminalLayout);

    terminal->installEventFilter(this);
    connect(terminal, &QPlainTextEdit::cursorPositionChanged, this, &MainWindow::clampCursor);
    connect(terminal, &QPlainTextEdit::selectionChanged,this, &MainWindow::clampCursor);

    // NEW: hide the scroll bars (the wheel and keyboard still scroll)
    terminal->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    promptArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    // lock the two panes together. When one scroll bar moves, move the other.
    // No endless loop: setValue() does nothing when the value is already the same.
    connect(terminal->verticalScrollBar(), &QScrollBar::valueChanged,
            promptArea->verticalScrollBar(), &QScrollBar::setValue);
    connect(promptArea->verticalScrollBar(), &QScrollBar::valueChanged,
            terminal->verticalScrollBar(), &QScrollBar::setValue);

    parser = new CommandParser();

    connect(parser, &CommandParser::forwardSignal, this, &MainWindow::clear);
    connect(parser, &CommandParser::output, this, &MainWindow::print);

    applyTerminalStyle();
    applyRoundedCorners();
    applyTitleBar();

    prompt();
    terminal->moveCursor(QTextCursor::End);


    promptStartPos = terminal->textCursor().position();
    currentDeletelim = terminal->textCursor().position();

}


bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    // Isolate messages belonging exclusively to your target text edit widget
    if (watched == terminal && event->type() == QEvent::KeyPress) {

        // Cast the generic event to access keyboard properties safely
        QKeyEvent *keyEvent = static_cast<QKeyEvent*>(event);
        int cursorPosition = terminal->textCursor().position();

        // Target destructive keys when the cursor resides inside the protected zone (0-30)
        if (cursorPosition <= currentDeletelim && (keyEvent->key() == Qt::Key_Backspace || keyEvent->key() == Qt::Key_Delete)) {
            return true; // Returns true to kill the event; Qt drops the keystroke completely
        }
        // Up/Down = command history. Only when the input is a single line
        // (in a multi-line input the arrows keep moving between lines).
        if ((keyEvent->key() == Qt::Key_Up || keyEvent->key() == Qt::Key_Down)
            && keyEvent->modifiers() == Qt::NoModifier
            && currentDeletelim == promptStartPos) {
            showHistory(keyEvent->key() == Qt::Key_Up ? -1 : 1);
            return true;
        }
        if(keyEvent->key() == Qt::Key_Enter || keyEvent->key() == Qt::Key_Return){
            if (keyEvent->modifiers() & Qt::ShiftModifier){
                newLine();
                return true;
            }else{

                readCmd();
                prompt();
                currentDeletelim = terminal->textCursor().position();
                promptStartPos = terminal->textCursor().position();
                return true;
            }
        }
    }

    // Pass all other non-matching events (like regular typing or arrow keys) back to standard processing
    return QMainWindow::eventFilter(watched, event);
}

// This is the command prompt
void MainWindow::prompt()
{
    promptArea->appendPlainText("$.Note >");
    terminal->appendPlainText("");
    terminal->moveCursor(QTextCursor::End);
    terminal->setCurrentCharFormat(QTextCharFormat());   // stop red/green output colour leaking into what you type
}

void MainWindow::newLine()
{
    promptArea->appendPlainText(".");
    terminal->appendPlainText("");
    terminal->moveCursor(QTextCursor::End);
    currentDeletelim = terminal->textCursor().position();
}

// This function reads the command from the use
void MainWindow::readCmd()
{
    QTextCursor curser(terminal->document());
    curser.setPosition(promptStartPos, QTextCursor::MoveAnchor);
    curser.movePosition(QTextCursor::End, QTextCursor::KeepAnchor);

    QString cmd = curser.selectedText();
    cmd.replace(QChar::ParagraphSeparator,'\n');
    cmd.replace(QChar::LineSeparator, '\n');

    qDebug() << cmd;

    // remember single-line commands for the Up/Down arrows (no duplicates in a row)
    if (!cmd.trimmed().isEmpty() && !cmd.contains('\n')) {
        if (history.isEmpty() || history.last() != cmd) {
            history << cmd;
        }
    }
    historyIndex = history.size();   // "one past the end" = the empty line

    //CommandParser Parser;
    parser->parse(cmd);
}

void MainWindow::applyTerminalStyle()
{
    resize(960, 600);
    setWindowOpacity(0.90);

    QFont font;
    font.setFamilies({"Cascadia Mono", "Cascadia Code", "Consolas", "Courier New"});
    font.setStyleHint(QFont::Monospace);
    font.setPointSize(12);

    QString theme = R"(
        QPlainTextEdit {
            background-color: rgba(12, 12, 12, 215);
            color: #f2f2f2;
            border: none;
            padding: 8px 10px 8px 0px;
            selection-background-color: #3a96dd;
            selection-color: #ffffff;
        }
        QScrollBar:vertical {
            background: transparent;
            width: 10px;
            margin: 0;
        }
        QScrollBar::handle:vertical {
            background: rgba(255, 255, 255, 70);
            min-height: 30px;
            border-radius: 2px;
        }
        QScrollBar::handle:vertical:hover {
            background: rgba(255, 255, 255, 120);
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical,
        QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical {
            background: none;
            height: 0;
        }
    )";
    // Dark acrylic-like colors
    setStyleSheet("QMainWindow { background-color: #0c0c0c; }");

    terminal->setFont(font);
    terminal->setFrameShape(QFrame::NoFrame);
    terminal->setCursorWidth(3);
    terminal->setTabStopDistance(QFontMetricsF(font).horizontalAdvance(' ') * 4);
    terminal->setStyleSheet(theme);

    promptArea->setFont(font);

    // make the prompt column exactly as wide as "$.Note >" (plus padding),
    // instead of a % of the window. The terminal takes all the remaining width.
    QFontMetrics fm(font);
    promptArea->setFixedWidth(fm.horizontalAdvance("$.Note >") + 30);
    promptArea->setFrameShape(QFrame::NoFrame);
    promptArea->setCursorWidth(3);
    promptArea->setStyleSheet(theme +"QPlainTextEdit { padding: 8px 0px 8px 10px; text-align: center; }" );

}

void MainWindow::applyTitleBar()
{
    // Remove the native title bar, keep the other default window hints
    setWindowFlags(windowFlags() | Qt::FramelessWindowHint);

#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(winId());
    LONG_PTR style = GetWindowLongPtr(hwnd, GWL_STYLE);
    SetWindowLongPtr(hwnd, GWL_STYLE,
                     style | WS_THICKFRAME | WS_CAPTION | WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
    // Make Windows re-read the frame
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                 SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
#endif

    titleBar = new TitleBar("sys_note", central);
    mainLayout->insertWidget(0, titleBar);   // above the terminal
    mainLayout->setSpacing(0);
}

void MainWindow::clampCursor()
{
    QTextCursor c = terminal->textCursor();
    int pos    = c.position();
    int anchor = c.anchor();

    if (pos >= currentDeletelim && anchor >= currentDeletelim)
        return;   // already in the editable zone

    pos    = qMax(pos,    currentDeletelim);
    anchor = qMax(anchor, currentDeletelim);

    c.setPosition(anchor);
    c.setPosition(pos, QTextCursor::KeepAnchor);
    terminal->setTextCursor(c);
}

// write text into the terminal. Every line gets a matching empty line in
// promptArea so the two panes stay lined up. Colour depends on the kind of message.
void MainWindow::print(const QString &text, OutputKind kind)
{
    QTextCharFormat fmt;                         // empty format = normal colour
    if (kind == OutSuccess) {
        fmt.setForeground(QColor("#16c60c"));    // green
    } else if (kind == OutError) {
        fmt.setForeground(QColor("#e74856"));    // red
    }

    QStringList lines = text.split('\n');
    for (const QString &line : lines) {
        promptArea->appendPlainText("");
        terminal->appendPlainText(line);

        // select the line we just added and colour it
        QTextCursor c(terminal->document()->lastBlock());
        c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        c.mergeCharFormat(fmt);
    }
    terminal->moveCursor(QTextCursor::End);
}

// replace what is typed after the prompt with an older command.
// direction -1 = Up (older), +1 = Down (newer).
void MainWindow::showHistory(int direction)
{
    if (history.isEmpty()) return;

    historyIndex += direction;
    if (historyIndex < 0) historyIndex = 0;
    if (historyIndex > history.size()) historyIndex = history.size();

    // select everything the user typed after the prompt...
    QTextCursor c(terminal->document());
    c.setPosition(promptStartPos);
    c.movePosition(QTextCursor::End, QTextCursor::KeepAnchor);

    // ...and replace it (index == size means "empty line")
    if (historyIndex == history.size()) {
        c.removeSelectedText();
    } else {
        // pass an empty QTextCharFormat so the text does NOT copy the
        // colour of the output line above it
        c.insertText(history[historyIndex], QTextCharFormat());
    }
    terminal->moveCursor(QTextCursor::End);
    terminal->setCurrentCharFormat(QTextCharFormat());   // typing after Up/Down also stays normal
}

void MainWindow::clear()
{
    currentDeletelim = 0;   // reset first, so clampCursor doesn't aim past the end of the emptied terminal
    terminal->clear();
    promptArea->clear();
    currentDeletelim = terminal->textCursor().position();
}

#ifdef Q_OS_WIN
// Native drag + resize for the frameless window (Snap, double-click maximize, etc.)
bool MainWindow::nativeEvent(const QByteArray &eventType, void *message, qintptr *result)
{
    if (eventType == "windows_generic_MSG") {
        MSG *msg = static_cast<MSG *>(message);

        if (msg->message == WM_NCCALCSIZE && msg->wParam == TRUE) {
            auto *params = reinterpret_cast<NCCALCSIZE_PARAMS *>(msg->lParam);

            // A maximized window is positioned slightly bigger than the screen
            // (the invisible resize border hangs off the edges), so pull it back in.
            if (IsZoomed(msg->hwnd)) {
                const int f = GetSystemMetrics(SM_CXSIZEFRAME) + GetSystemMetrics(SM_CXPADDEDBORDER);
                params->rgrc[0].left   += f;
                params->rgrc[0].right  -= f;
                params->rgrc[0].top    += f;
                params->rgrc[0].bottom -= f;
            }

            *result = 0;      // no native frame: client area = whole window
            return true;
        }

        if (msg->message == WM_NCHITTEST) {
            const QPoint globalPos = QCursor::pos();
            const QPoint p = mapFromGlobal(globalPos);

            // 1) Resize borders (not while maximized)
            if (!isMaximized()) {
                const int b = 6;
                const bool left   = p.x() < b;
                const bool right  = p.x() >= width()  - b;
                const bool top    = p.y() < b;
                const bool bottom = p.y() >= height() - b;

                if (top && left)     { *result = HTTOPLEFT;     return true; }
                if (top && right)    { *result = HTTOPRIGHT;    return true; }
                if (bottom && left)  { *result = HTBOTTOMLEFT;  return true; }
                if (bottom && right) { *result = HTBOTTOMRIGHT; return true; }
                if (left)            { *result = HTLEFT;        return true; }
                if (right)           { *result = HTRIGHT;       return true; }
                if (top)             { *result = HTTOP;         return true; }
                if (bottom)          { *result = HTBOTTOM;      return true; }
            }

            // 2) Dragging by the title bar (anywhere that isn't a button)
            if (titleBar && p.y() < titleBar->height()) {
                QWidget *child = titleBar->childAt(titleBar->mapFromGlobal(globalPos));
                if (!qobject_cast<QAbstractButton *>(child)) {
                    *result = HTCAPTION;
                    return true;
                }
            }
        }
    }
    return QMainWindow::nativeEvent(eventType, message, result);
}
#endif

void MainWindow::applyRoundedCorners()
{
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(winId());
    int corner = 2; // DWMWCP_ROUND
    DwmSetWindowAttribute(hwnd, 33 , &corner, sizeof(corner));
#endif
}

MainWindow::~MainWindow() {}
