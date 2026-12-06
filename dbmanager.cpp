#include "dbmanager.h"
#include "globals.h"
#include <QFileInfo>
#include <QDebug>

dbManager::dbManager(QString instruction, Note *note) {

    this->instruction = instruction;
    this->note = *note;

}

void dbManager::execute(){
    QString cmd = instruction.toLower();
    QString name = note.getName();

    // every command that touches files needs the notes folder to exist
    bool usesFolder = (cmd != "clear" && cmd != "help" && cmd != "setdir");
    if (usesFolder && !QDir(currentDir).exists()) {
        showError("Notes folder not found: " + currentDir + "\nUse:  setdir <folder>");
        return;
    }

    // commands that take a note name need a name that is safe as a file name
    bool usesName = (cmd == "add" || cmd == "append" || cmd == "replace" || cmd == "edit"
                     || cmd == "delete" || cmd == "confirmdelete" || cmd == "read");
    if (usesName && !isValidName(name)) {
        return;
    }

    if(cmd == "add"){
        if (QFile::exists(filePath(name))) {
            //don't decide for the user, ask. The parser remembers the note
            // and calls us again with "append" or "replace" once the user answers.
            emit ask("Note '" + name + "' already exists. Append or replace? (a/r)");
        } else {
            createNote(note, false);
        }

    }else if(cmd == "append"){        // only used after the user answered "a"
        createNote(note, true);

    }else if(cmd == "replace"){       // only used after the user answered "r"
        createNote(note, false);

    }else if(cmd == "edit"){
        if (!QFile::exists(filePath(name))) {
            showError("Note '" + name + "' not found. Use add to create it.");
        } else {
            createNote(note, false);  // edit = replace the old content with the new one
        }

    }else if(cmd == "read"){
        readNote(name);

    }else if(cmd == "delete"){
        // check first, then ask. The real delete is "confirmdelete".
        if (!QFile::exists(filePath(name))) {
            showError("Note '" + name + "' not found.");
        } else {
            emit ask("Delete '" + name + "'? This cannot be undone. (y/n)");
        }

    }else if(cmd == "confirmdelete"){
        deleteNote(name);

    }else if(cmd == "list"){
        listNotes();

    }else if(cmd == "search"){
        searchNotes(note.getNote());

    }else if(cmd == "setdir"){
        setDirectory(note.getNote());

    }else if(cmd == "clear"){
        emit clear();

    }else if(cmd == "help"){
        showHelp();

    }
}


// append == true  -> add to the end of the file (with a --- separator)
// append == false -> overwrite the file
void dbManager::createNote(const Note &n, bool append){
    QString path = filePath(n.getName());
    bool existedBefore = QFile::exists(path);

    QFile file(path);
    QIODevice::OpenMode mode = QIODevice::WriteOnly | QIODevice::Text;
    if (append) {
        mode |= QIODevice::Append;
    } else {
        mode |= QIODevice::Truncate;
    }

    if (!file.open(mode)) {
        qDebug() << "Failed to create or open Markdown file:" << file.errorString();
        showError("Could not save the note: " + file.errorString());
        return;
    }
    QStringList tags = n.getTags();
    QTextStream out(&file);
    if (append && existedBefore) {
        out << "\n---\n\n";            //separator between entries
    }
    out << n.getTimestamp().toString("HH:mm") << "\n\n";
    out << "Status: " << n.getStatus() << "\n\n";
    out << "Tags: ";
    for(const QString& tag : tags){
        out << "[[" << tag << "]] ";
    }
    out << "\n\n";
    out << n.getNote() << "\n";         //end the file with a newline

    file.close();
    qDebug() << "Success!";

    //tell the user what happened
    QString what = "Created ";
    if (append && existedBefore) {
        what = "Appended to ";
    } else if (existedBefore) {
        what = "Replaced ";
    }
    showSuccess(what + n.getName() + ".md");
}


// Full path of a note: folder + name + ".md"
// QDir::filePath adds the "/" between folder and file for us.
QString dbManager::filePath(const QString &name)
{
    return QDir(currentDir).filePath(name + ".md");
}

// A note name becomes a file name, so it can't be empty or contain
// characters Windows doesn't allow (this also blocks "..\" tricks).
bool dbManager::isValidName(const QString &name)
{
    if (name.trimmed().isEmpty()) {
        showError("The note name cannot be empty.");
        return false;
    }
    QString forbidden = "\\/:*?\"<>|";
    for (int i = 0; i < name.size(); ++i) {
        if (forbidden.contains(name[i])) {
            showError("A note name cannot contain any of these:  \\ / : * ? \" < > |");
            return false;
        }
    }
    return true;
}

// All the .md file names in the notes folder, sorted by name
QStringList dbManager::noteFiles()
{
    QDir dir(currentDir);
    QStringList filters;
    filters << "*.md";
    return dir.entryList(filters, QDir::Files, QDir::Name);
}

void dbManager::showInfo(const QString &text)    { emit output(text, OutNormal); }
void dbManager::showSuccess(const QString &text) { emit output(text, OutSuccess); }
void dbManager::showError(const QString &text)   { emit output(text, OutError); }

void dbManager::readNote(const QString &name)
{
    QFile file(filePath(name));
    if (!file.exists()) {
        showError("Note '" + name + "' not found.");
        return;
    }
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        showError("Could not open the note: " + file.errorString());
        return;
    }
    QTextStream in(&file);
    showInfo(in.readAll().trimmed());
    file.close();
}

void dbManager::deleteNote(const QString &name)
{
    if (QFile::remove(filePath(name))) {
        qDebug() << "File deleted successfully.";
        showSuccess("Deleted " + name + ".md");
    } else {
        qDebug() << "Failed to delete file (it may not exist or is open elsewhere).";
        showError("Could not delete '" + name + "' (it may be open in another program).");
    }
}

void dbManager::listNotes()
{
    QStringList files = noteFiles();
    if (files.isEmpty()) {
        showInfo("No notes found in " + currentDir);
        return;
    }
    QString text = QString::number(files.size()) + " note(s):";
    for (const QString &fileName : files) {
        // "uni.md" -> "uni"
        text += "\n  - " + QFileInfo(fileName).completeBaseName();
    }
    showInfo(text);
}

// Looks at every line of every note. Tags are written inside the file
// ("Tags: [[aws]]"), so searching "aws" also finds notes with that tag.
void dbManager::searchNotes(const QString &term)
{
    QStringList files = noteFiles();
    QString text;
    int notesFound = 0;

    for (const QString &fileName : files) {
        QFile file(QDir(currentDir).filePath(fileName));
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            continue;   // skip files we can't open
        }
        QTextStream in(&file);
        QString matches;
        while (!in.atEnd()) {
            QString line = in.readLine();
            if (line.contains(term, Qt::CaseInsensitive)) {
                matches += "\n      " + line.trimmed();
            }
        }
        if (!matches.isEmpty()) {
            notesFound++;
            text += "\n  " + QFileInfo(fileName).completeBaseName() + ":" + matches;
        }
    }

    if (notesFound == 0) {
        showInfo("No notes contain \"" + term + "\".");
    } else {
        showInfo(QString::number(notesFound) + " note(s) match \"" + term + "\":" + text);
    }
}

void dbManager::setDirectory(const QString &path)
{
    if (path.trimmed().isEmpty()) {
        showInfo("Current folder: " + currentDir);   // "setdir" alone just shows it
        return;
    }
    QDir dir(path.trimmed());
    if (!dir.exists()) {
        showError("Folder does not exist: " + path);
        return;
    }
    currentDir = QDir::toNativeSeparators(dir.absolutePath());
    saveCurrentDir();                                 // remember it for next time
    showSuccess("Notes folder set to: " + currentDir);
}

void dbManager::showHelp()
{
    showInfo("Commands:\n"
             "  add [name] -t tag1 tag2 \"text\"   save a note (name and tags are optional)\n"
             "  edit name -t tag1 \"new text\"     replace the content of an existing note\n"
             "  read name                        show a note\n"
             "  delete name                      delete a note (asks first)\n"
             "  list                             list all notes in the folder\n"
             "  search word                      find notes containing a word or tag\n"
             "  setdir folder                    change the notes folder\n"
             "  clear                            clear the screen\n"
             "  help                             show this help\n"
             "\n"
             "Shift+Enter = new line,  Up/Down = previous commands");
}
