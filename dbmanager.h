#ifndef DBMANAGER_H
#define DBMANAGER_H

#include <QString>
#include <QSqldatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QFile>
#include <QDir>
#include <QTextStream>
#include "note.h"
#include "globals.h"

class dbManager: public QObject
{
    Q_OBJECT

public:
    dbManager(QString instruction, Note *note);
    void createNote(const Note &n, bool append);
    void execute();

signals:
    void clear();
    void output(const QString &text, OutputKind kind);
    void ask(const QString &question);

private:
    QString instruction;
    Note note;

    QString filePath(const QString &name);
    bool isValidName(const QString &name);
    QStringList noteFiles();
    void showInfo(const QString &text);
    void showSuccess(const QString &text);
    void showError(const QString &text);
    void readNote(const QString &name);
    void deleteNote(const QString &name);
    void listNotes();
    void searchNotes(const QString &term);
    void setDirectory(const QString &path);
    void showHelp();
};

#endif // DBMANAGER_H
