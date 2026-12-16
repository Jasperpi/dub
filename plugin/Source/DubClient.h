#pragma once

#include <juce_core/juce_core.h>

#include <atomic>

namespace dub
{

/** The answer to one request to the Dub app. */
struct Response
{
    int status = 0;          // HTTP status; 0 when Dub couldn't be reached
    juce::var body;          // the JSON Dub sent back
    juce::String error;      // a sentence for the person, when something failed

    bool ok() const noexcept { return status >= 200 && status < 300; }
};

/** Talks to the Dub app over its local web API (127.0.0.1, ports 8765 to 8774).

    Plain HTTP/1.0 over a socket, so it behaves the same inside every host:
    no NSURLSession, no App Transport Security, no proxies. Every call blocks,
    so make them from a background thread. Safe to share between threads.
*/
class Client
{
public:
    static constexpr int firstPort = 8765;
    static constexpr int portCount = 10;

    /** Finds a running Dub and remembers its port. Returns its /api/ping answer,
        or a void var when Dub isn't running. */
    juce::var connect (int timeoutMs = 600);

    bool isConnected() const noexcept { return port.load() != 0; }

    /** Makes every request in progress, and every later one, give up at once.
        For shutting down: a search can otherwise take many seconds. */
    void cancelAll() noexcept { cancelled = true; }
    int getPort() const noexcept { return port.load(); }
    void forget() noexcept { port = 0; }

    Response get (const juce::String& path, int timeoutMs = 5000);
    Response post (const juce::String& path, const juce::var& body, int timeoutMs = 5000);

    /** One request to one port, with nothing remembered. */
    static Response request (int port, const juce::String& method, const juce::String& path,
                             const juce::String& body, int timeoutMs,
                             const std::atomic<bool>* cancel = nullptr);

private:
    Response send (const juce::String& method, const juce::String& path,
                   const juce::String& body, int timeoutMs);

    std::atomic<int> port { 0 };
    std::atomic<bool> cancelled { false };
};

/** A JSON object built from name/value pairs. */
juce::var object (std::initializer_list<std::pair<const char*, juce::var>> fields);

/** "3:07", or "1:02:03"; empty for an unknown length. */
juce::String clock (double seconds);

/** "4.2 MB" */
juce::String megabytes (juce::int64 bytes);

/** True for a YouTube or SoundCloud link (the hosts Dub accepts). */
bool isDubLink (const juce::String& text);

} // namespace dub
