#include "DubClient.h"

namespace dub
{

namespace
{
    juce::String reasonFor (int status, const juce::var& body)
    {
        if (auto e = body.getProperty ("error", {}).toString(); e.isNotEmpty())
            return e;
        if (status == 404)
            return "This Dub is too old for that. Update Dub, then try again.";
        return "Dub answered with an error (" + juce::String (status) + ").";
    }
}

Response Client::request (int port, const juce::String& method, const juce::String& path,
                          const juce::String& body, int timeoutMs, const std::atomic<bool>* cancel)
{
    Response r;
    if (cancel != nullptr && cancel->load())
    {
        r.error = "Cancelled.";
        return r;
    }
    juce::StreamingSocket socket;

   #if JUCE_WINDOWS
    // Windows takes two seconds to say that nothing listens on a port. Dub's
    // own ports answer at once, so don't wait for that on each of the ten.
    const auto connectMs = juce::jmin (timeoutMs, 250);
   #else
    const auto connectMs = timeoutMs;
   #endif
    if (! socket.connect ("127.0.0.1", port, connectMs))
    {
        r.error = "Dub isn't running.";
        return r;
    }

    const auto payload = body.toStdString();
    juce::String head;
    head << method << " " << path << " HTTP/1.0\r\n"
         << "Host: 127.0.0.1:" << port << "\r\n"
         << "User-Agent: DubPlugin/" << DUB_VERSION << "\r\n"
         << "Accept: application/json\r\n"
         << "Connection: close\r\n";
    if (method == "POST")
        head << "Content-Type: application/json\r\n"
             << "Content-Length: " << (int) payload.size() << "\r\n";
    head << "\r\n";

    const auto request = head.toStdString() + payload;
    for (size_t sent = 0; sent < request.size();)
    {
        const auto n = socket.write (request.data() + sent, (int) (request.size() - sent));
        if (n <= 0)
        {
            r.error = "Lost the connection to Dub.";
            return r;
        }
        sent += (size_t) n;
    }

    // Dub's server speaks HTTP/1.0 and closes the connection when it's done.
    juce::MemoryBlock received;
    char buffer[16384];
    const auto deadline = juce::Time::getMillisecondCounter() + (juce::uint32) timeoutMs;

    for (;;)
    {
        const auto left = (int) deadline - (int) juce::Time::getMillisecondCounter();
        if (cancel != nullptr && cancel->load())
        {
            r.error = "Cancelled.";
            return r;
        }
        if (left <= 0)
        {
            r.error = "Dub took too long to answer.";
            return r;
        }
        const auto ready = socket.waitUntilReady (true, juce::jmin (left, 250));
        if (ready < 0)
            break;
        if (ready == 0)
            continue;
        const auto n = socket.read (buffer, (int) sizeof (buffer), false);
        if (n <= 0)
            break;
        received.append (buffer, (size_t) n);
        if (received.getSize() > 8 * 1024 * 1024)
            break;
    }

    const auto text = received.toString();
    const auto split = text.indexOf ("\r\n\r\n");
    if (split < 0)
    {
        r.error = "Dub sent back something unexpected.";
        return r;
    }

    const auto statusLine = text.upToFirstOccurrenceOf ("\r\n", false, false);
    r.status = statusLine.fromFirstOccurrenceOf (" ", false, false).getIntValue();

    // The body is UTF-8 JSON; error pages from Python's server are HTML and parse to void.
    const auto bodyStart = (size_t) text.substring (0, split + 4).getNumBytesAsUTF8();
    const auto bodyText = juce::String::fromUTF8 (static_cast<const char*> (received.getData()) + bodyStart,
                                                  (int) (received.getSize() - bodyStart));
    r.body = juce::JSON::parse (bodyText);

    if (! r.ok())
        r.error = reasonFor (r.status, r.body);
    return r;
}

juce::var Client::connect (int timeoutMs)
{
    // The port that worked last time first, then the rest in order.
    juce::Array<int> ports;
    if (auto known = port.load())
        ports.add (known);
    for (int p = firstPort; p < firstPort + portCount; ++p)
        ports.addIfNotAlreadyThere (p);

    for (auto p : ports)
    {
        auto r = request (p, "GET", "/api/ping", {}, timeoutMs, &cancelled);
        if (r.ok() && (bool) r.body.getProperty ("dub", false))
        {
            port = p;
            return r.body;
        }
    }
    port = 0;
    return {};
}

Response Client::send (const juce::String& method, const juce::String& path,
                       const juce::String& body, int timeoutMs)
{
    if (cancelled)
    {
        Response r;
        r.error = "Cancelled.";
        return r;
    }
    if (! isConnected() && connect().isVoid())
    {
        Response r;
        r.error = "Dub isn't running.";
        return r;
    }

    auto r = request (port.load(), method, path, body, timeoutMs, &cancelled);
    if (r.status == 0 && r.error == "Dub isn't running.")
    {
        // Dub may have restarted on another port.
        if (! connect().isVoid())
            r = request (port.load(), method, path, body, timeoutMs, &cancelled);
    }
    return r;
}

Response Client::get (const juce::String& path, int timeoutMs)
{
    return send ("GET", path, {}, timeoutMs);
}

Response Client::post (const juce::String& path, const juce::var& body, int timeoutMs)
{
    return send ("POST", path, juce::JSON::toString (body, true), timeoutMs);
}

juce::var object (std::initializer_list<std::pair<const char*, juce::var>> fields)
{
    auto* o = new juce::DynamicObject();
    for (auto& [name, value] : fields)
        o->setProperty (name, value);
    return juce::var (o);
}

juce::String clock (double seconds)
{
    if (seconds <= 0)
        return {};
    const auto s = (int) std::lround (seconds);
    const auto h = s / 3600, m = (s % 3600) / 60, sec = s % 60;
    if (h > 0)
        return juce::String::formatted ("%d:%02d:%02d", h, m, sec);
    return juce::String::formatted ("%d:%02d", m, sec);
}

juce::String megabytes (juce::int64 bytes)
{
    const auto mb = (double) bytes / 1.0e6;
    return mb < 10.0 ? juce::String (mb, 1) + " MB" : juce::String (juce::roundToInt (mb)) + " MB";
}

bool isDubLink (const juce::String& text)
{
    const auto t = text.trim();
    if (! (t.startsWithIgnoreCase ("http://") || t.startsWithIgnoreCase ("https://")))
        return false;
    auto host = t.fromFirstOccurrenceOf ("://", false, false)
                 .upToFirstOccurrenceOf ("/", false, false)
                 .upToFirstOccurrenceOf ("?", false, false)
                 .toLowerCase();
    for (auto* h : { "youtube.com", "youtu.be", "soundcloud.com" })
        if (host == h || host.endsWith (juce::String (".") + h))
            return true;
    return false;
}

} // namespace dub
