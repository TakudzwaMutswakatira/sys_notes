#ifndef COMMANDPARSER_H
#define COMMANDPARSER_H

#include <QString>
#include "dbmanager.h"
#include "note.h"
#include "globals.h"

class CommandParser : public QObject
{
    Q_OBJECT
public:
    CommandParser();
    dbManager* getDbManager() const { return m_manager; }

    void parse(QString &cmd);

private:
    QString cmd;
    dbManager* m_manager = nullptr;

    // NEW
    void run(const QString &instruction, const Note &note);
    void handleAnswer(const QString &answer);
    QString cleanName(const QString &token);
    QString lastInstruction;
    Note lastNote;
    bool waitingForAnswer = false;

signals:
    void forwardSignal();
    void output(const QString &text, OutputKind kind);

private slots:
    void onAsk(const QString &question);
};

#endif // COMMANDPARSER_H
