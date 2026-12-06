#include "commandparser.h"
#include <QDebug>
#include <QDate>
#include <QRegularExpression>
#include "note.h"
#include "dbmanager.h"
CommandParser::CommandParser() {
}

void CommandParser::parse(QString &cmd)
{

    this->cmd = cmd;

    //if the last command asked a question ("Delete? y/n"),
    // this line is the answer, not a new command.
    if (waitingForAnswer) {
        handleAnswer(cmd.trimmed().toLower());
        return;
    }

    QStringList cmdTokens;
    QRegularExpression re(R"((\[[^\]]*\])|(\"[^\"]*\")|(\'[^\']*\')|(--?[a-zA-Z0-9_-]+)|(\S+))");
    QRegularExpression nm(R"(^\[([^\]]+)\])");
    QRegularExpressionMatchIterator i = re.globalMatch(cmd);

    while (i.hasNext()) {
        QRegularExpressionMatch match = i.next();
        QString token = match.captured(0);

        token.remove(QRegularExpression("^\"|\"$|^'|'$"));
        cmdTokens << token;

    }

    if (cmdTokens.isEmpty()) return;

    QString instruction = cmdTokens[0].toLower();

    // ---- commands that need no note ----
    if (instruction == "list" || instruction == "clear" || instruction == "help") {
        run(instruction, Note());
        return;
    }

    // ---- commands that only need a name:  delete uni   /   read [uni] ----
    if (instruction == "delete" || instruction == "read") {
        if (cmdTokens.size() != 2) {
            emit output("Usage: " + instruction + " <name>", OutError);
            return;
        }
        run(instruction, Note(cleanName(cmdTokens[1]), QString()));
        return;
    }

    // ---- commands that take free text: search study plan  /  setdir C:\My Notes ----
    // The note's "content" is reused to carry that text to the dbManager.
    if (instruction == "search" || instruction == "setdir") {
        QString text = cmdTokens.mid(1).join(" ");
        if (instruction == "search" && text.isEmpty()) {
            emit output("Usage: search <word>", OutError);
            return;
        }
        run(instruction, Note(QString(), text));
        return;
    }

    if (instruction != "add" && instruction != "edit") {
        emit output("Unknown command: " + instruction + "   (type help)", OutError);
        return;
    }

    // ---- add / edit logic ----
    QString name;
    bool hasName = false;
    if (instruction == "edit") {
        // edit needs a name:  edit uni "new text"
        if (cmdTokens.size() < 2) {
            emit output("Usage: edit <name> -t tag1 tag2 \"new text\"", OutError);
            return;
        }
        name = cleanName(cmdTokens[1]);
    } else {
        // add: the name is optional. With no name we use today's date
        name = QDate::currentDate().toString("yyyy-MM-dd");
        if (cmdTokens.size() > 1) {
            QRegularExpressionMatch m = nm.match(cmdTokens[1]);
            if (m.hasMatch()) {
                name = m.captured(1);
                hasName = true;
            }
        }
    }

    QString noteContent = cmdTokens.last();

    int tagIndex = cmdTokens.indexOf("-t");
    QStringList tags;

    if (tagIndex != -1 && tagIndex + 1 < cmdTokens.size()){
        for(int i = tagIndex + 1; i < cmdTokens.size() -1; i++){
            tags << cmdTokens[i];
            qDebug() << tags;
        }

    }

    // check the shape of the command so nothing is silently ignored.
    // firstArg = position of the first thing after the name (either -t or the text)
    int firstArg = (instruction == "edit" || hasName) ? 2 : 1;
    bool ok;
    if (tagIndex == -1) {
        ok = (cmdTokens.size() == firstArg + 1);          // just: add [name] "text"
    } else {
        ok = (tagIndex == firstArg && tags.size() > 0);   // add [name] -t tags... "text"
    }
    if (!ok) {
        if (instruction == "edit")
            emit output("Usage: edit <name> -t tag1 tag2 \"new text\"", OutError);
        else
            emit output("Usage: add [name] -t tag1 tag2 \"note text\"\n"
                        "Put the name in [brackets] and the text in \"quotes\".", OutError);
        return;
    }

    Note note(name,noteContent,tags);
    run(instruction, note);

    qDebug().noquote() << tags ;

}

// creates the dbManager, connects its signals, runs it.
void CommandParser::run(const QString &instruction, const Note &note)
{
    lastInstruction = instruction;
    lastNote = note;

    if (m_manager) {
        m_manager->deleteLater();
        m_manager = nullptr;
    }
    m_manager = new dbManager(instruction, &lastNote);   // dbManager makes its own copy

    connect(m_manager, &dbManager::clear, this, &CommandParser::forwardSignal);
    connect(m_manager, &dbManager::output, this, &CommandParser::output);  // pass text upward
    connect(m_manager, &dbManager::ask, this, &CommandParser::onAsk);
    m_manager->execute();
}

// the dbManager has a question. Show it and remember that the NEXT line is the answer.
void CommandParser::onAsk(const QString &question)
{
    waitingForAnswer = true;
    emit output(question, OutNormal);
}

// the user typed an answer. We re-run the command in its "confirmed" form.
void CommandParser::handleAnswer(const QString &answer)
{
    // copy first: run() overwrites lastInstruction / lastNote
    QString asked = lastInstruction;
    Note askedNote = lastNote;
    waitingForAnswer = false;

    if (asked == "add") {
        if (answer == "a" || answer == "append") {
            run("append", askedNote);
        } else if (answer == "r" || answer == "replace") {
            run("replace", askedNote);
        } else {
            emit output("Cancelled.", OutNormal);
        }
    } else if (asked == "delete") {
        if (answer == "y" || answer == "yes") {
            run("confirmdelete", askedNote);
        } else {
            emit output("Cancelled.", OutNormal);
        }
    }
}

// "[uni]" -> "uni", and "uni" stays "uni"
QString CommandParser::cleanName(const QString &token)
{
    if (token.size() >= 2 && token.startsWith('[') && token.endsWith(']')) {
        return token.mid(1, token.size() - 2);
    }
    return token;
}
