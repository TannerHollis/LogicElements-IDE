#pragma once

#include <QtCore/QByteArray>
#include <functional>

/**
 * Offers the commands to AI agents as the tools of an MCP server, https://modelcontextprotocol.io.
 *
 * It serves clients of the revision 2026-07-28, which say their version with each request, and older ones, which start
 * with "initialize". Neither needs anything to be remembered between two messages.
 */
namespace McpServer {
/** What to answer to a message of the client, or nothing. Both are one line of JSON, here without its end */
QByteArray answer(const QByteArray& message);

/** Reads messages, one on each line, and writes the answers, until there are no more */
int run(const std::function<bool(QByteArray&)>& readLine, const std::function<void(const QByteArray&)>& write);
}
