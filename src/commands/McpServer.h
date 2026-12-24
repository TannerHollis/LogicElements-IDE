#pragma once

#include "Command.h"
#include <QtCore/QByteArray>
#include <QtCore/QJsonObject>
#include <functional>

/**
 * Offers the commands to AI agents as the tools of an MCP server, https://modelcontextprotocol.io.
 *
 * It serves clients of the revision 2026-07-28, which say their version with each request, and older ones, which start
 * with "initialize". All that it remembers between two messages is the name that an older client gave then: what the client
 * changes in a project gets that name in the history.
 */
class McpServer
{
public:
    /** onlyRead: it offers only the commands that change nothing */
    explicit McpServer(bool onlyRead = false) : m_onlyRead(onlyRead) {}

    /** What to answer to a message of the client, or nothing. Both are one line of JSON, here without its end */
    QByteArray answer(const QByteArray& message);
    /** Reads messages, one on each line, and writes the answers, until there are no more */
    int run(const std::function<bool(QByteArray&)>& readLine, const std::function<void(const QByteArray&)>& write);

private:
    QJsonObject answerTo(const QJsonValue& message);
    QJsonObject resultOf(const QString& method, const QJsonObject& params);
    QJsonObject callTool(const QJsonObject& params) const;
    bool offers(const Command& command) const { return !m_onlyRead || command.writes.isEmpty(); }

    bool m_onlyRead;
    QString m_client;
};
