#include "DubSession.h"
#include "HostActions.h"

namespace dub
{

juce::String Copy::formatName() const
{
    if (format == "wav")
        return rate > 0 ? "WAV " + juce::String (rate / 1000.0, rate % 1000 != 0 ? 1 : 0) + " kHz" : "WAV";
    return "MP3 " + juce::String (kbps);
}

// =============================================================== Preview

Preview::Preview()
{
    formats.registerBasicFormats();
    thread.startThread();
}

Preview::~Preview()
{
    transport.setSource (nullptr);
    source.reset();
    thread.stopThread (2000);
}

void Preview::prepare (double sampleRate, int blockSize)
{
    transport.prepareToPlay (blockSize, sampleRate);
    scratch.setSize (2, juce::jmax (blockSize, 512), false, true, false);
    prepared = true;
}

void Preview::release()
{
    prepared = false;
    transport.releaseResources();
}

void Preview::render (juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (! prepared || ! transport.isPlaying() || buffer.getNumChannels() == 0)
        return;

    constexpr float gain = 0.8f;  // a little under unity, so it doesn't clip a busy mix
    while (numSamples > 0)
    {
        const auto n = juce::jmin (numSamples, scratch.getNumSamples());
        juce::AudioSourceChannelInfo info (&scratch, 0, n);
        transport.getNextAudioBlock (info);

        if (buffer.getNumChannels() == 1)
        {
            buffer.addFrom (0, startSample, scratch, 0, 0, n, gain * 0.5f);
            buffer.addFrom (0, startSample, scratch, 1, 0, n, gain * 0.5f);
        }
        else
        {
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.addFrom (ch, startSample, scratch, juce::jmin (ch, 1), 0, n, gain);
        }
        startSample += n;
        numSamples -= n;
    }
}

bool Preview::play (const juce::File& file)
{
    stop();
    transport.setSource (nullptr);
    source.reset();
    path = {};

    auto* reader = formats.createReaderFor (file);
    if (reader == nullptr)
        return false;

    const auto rate = reader->sampleRate;
    source = std::make_unique<juce::AudioFormatReaderSource> (reader, true);
    transport.setSource (source.get(), 32768, &thread, rate, 2);
    transport.setPosition (0);
    transport.start();
    path = file.getFullPathName();
    return true;
}

void Preview::stop()
{
    transport.stop();
}

double Preview::progress() const
{
    const auto length = transport.getLengthInSeconds();
    return length > 0 ? transport.getCurrentPosition() / length : 0.0;
}

// =============================================================== Session

Session::Session()
{
    addChangeListener (this);
    saved = toXml()->toString();
    checkDub();
    startTimer (3000);
}

Session::~Session()
{
    removeChangeListener (this);
    closing = true;
    client.cancelAll();
    stopTimer();
    pool.removeAllJobs (true, 8000);
}

template <typename Fn>
void Session::onMessageThread (Fn&& fn)
{
    juce::MessageManager::callAsync ([weak = juce::WeakReference<Session> (this), fn = std::forward<Fn> (fn)]() mutable
    {
        if (auto* self = weak.get())
            fn (*self);
    });
}

void Session::say (const juce::String& text)
{
    statusLine = text;
    sendChangeMessage();
}

void Session::timerCallback()
{
    // Keep looking for Dub until it's there; then check now and then that it still is.
    static constexpr int slowEvery = 5;
    if (linkState != Link::connected || ++tick % slowEvery == 0)
        checkDub();
}

void Session::checkDub (bool launch)
{
    if (checking)
        return;
    checking = true;
    if (launch && linkState != Link::connected)
    {
        linkState = Link::looking;
        sendChangeMessage();
    }

    pool.addJob ([this, launch]
    {
        auto info = client.connect();
        bool launched = false;
        if (info.isVoid() && launch)
        {
            launched = host::launchDub();
            // Dub takes a few seconds to start the first time.
            for (int i = 0; launched && info.isVoid() && i < 40 && ! closing; ++i)
            {
                juce::Thread::sleep (500);
                info = client.connect();
            }
        }

        onMessageThread ([info, launch, launched] (Session& s)
        {
            s.checking = false;
            const auto before = s.linkState;
            if (info.isVoid())
            {
                s.linkState = Link::missing;
                if (launch && ! launched)
                    s.statusLine = "Couldn't find the Dub app. Install it first (Get Dub).";
            }
            else
            {
                s.version = info.getProperty ("version", {}).toString();
                s.appFolder = info.getProperty ("out", {}).toString();
                s.linkState = (int) info.getProperty ("api", 1) >= 2 ? Link::connected : Link::tooOld;
            }
            if (before != s.linkState || launch)
                s.sendChangeMessage();
        });
    });
}

// ---------------------------------------------------------------- search

void Session::submit (const juce::String& raw)
{
    const auto text = raw.trim();
    if (text.isEmpty())
        return;

    const auto ticket = ++searchTicket;
    const auto isLink = isDubLink (text);
    const auto where = settings.source;
    searching = true;
    found.clear();
    note = isLink ? "Reading the link..." : "Searching " + juce::String (where == "soundcloud" ? "SoundCloud" : "YouTube") + "...";
    sendChangeMessage();

    pool.addJob ([this, ticket, isLink, text, where]
    {
        juce::Array<Result> results;
        juce::String message;

        if (isLink)
        {
            auto r = client.post ("/api/probe", object ({ { "url", text } }), 45000);
            if (r.ok())
            {
                Result one;
                one.url = text;
                one.title = r.body.getProperty ("title", text).toString();
                one.by = r.body.getProperty ("by", {}).toString();
                one.source = r.body.getProperty ("source", {}).toString();
                one.duration = (double) r.body.getProperty ("duration", 0.0);
                results.add (one);
            }
            else
                message = r.error;
        }
        else
        {
            auto r = client.post ("/api/search",
                                  object ({ { "query", text }, { "source", where }, { "limit", 15 } }), 45000);
            if (r.ok())
            {
                if (auto* list = r.body.getProperty ("results", {}).getArray())
                    for (auto& item : *list)
                    {
                        Result one;
                        one.title = item.getProperty ("title", {}).toString();
                        one.by = item.getProperty ("by", {}).toString();
                        one.url = item.getProperty ("url", {}).toString();
                        one.source = item.getProperty ("source", {}).toString();
                        one.duration = (double) item.getProperty ("duration", 0.0);
                        if (one.url.isNotEmpty())
                            results.add (one);
                    }
                if (results.isEmpty())
                    message = "Nothing found. Try other words.";
            }
            else
                message = r.error;
        }

        onMessageThread ([ticket, results, message] (Session& s)
        {
            if (ticket != s.searchTicket)
                return;  // a newer search replaced this one
            s.searching = false;
            s.found = results;
            s.note = message;
            s.sendChangeMessage();
        });
    });
}

// ----------------------------------------------------------------- files

const Copy* Session::copyWithId (int id) const
{
    for (auto& c : made)
        if (c.id == id)
            return &c;
    return nullptr;
}

Copy* Session::find (int id)
{
    for (auto& c : made)
        if (c.id == id)
            return &c;
    return nullptr;
}

juce::String Session::destination() const
{
    if (settings.folder.isNotEmpty())
        return host::shortPath (settings.folder);
    if (appFolder.isNotEmpty())
        return host::shortPath (appFolder) + " (Dub's folder)";
    return "Dub's folder";
}

void Session::download (const Result& r)
{
    Copy c;
    c.id = nextId++;
    c.title = r.title.isNotEmpty() ? r.title : r.url;
    c.url = r.url;
    c.format = settings.format;
    c.kbps = settings.kbps;
    c.rate = settings.format == "wav" ? settings.rate : 0;
    made.insert (0, c);
    while (made.size() > 40)
        made.removeLast();

    auto request = object ({ { "url", c.url }, { "format", c.format }, { "kbps", c.kbps } });
    if (c.rate > 0)
        request.getDynamicObject()->setProperty ("rate", c.rate);
    if (settings.folder.isNotEmpty())
        request.getDynamicObject()->setProperty ("dir", settings.folder);

    say ("Sent to Dub: " + c.title);
    const auto id = c.id;
    pool.addJob ([this, id, request] { runJob (id, request); });
}

void Session::runJob (int id, juce::var request)
{
    auto update = [this, id] (Copy::State state, int percent, juce::var job)
    {
        onMessageThread ([id, state, percent, job] (Session& s)
        {
            auto* c = s.find (id);
            if (c == nullptr)
                return;
            c->state = state;
            c->percent = percent;
            if (state == Copy::State::failed)
            {
                c->error = job.getProperty ("error", "That didn't work.").toString();
                s.statusLine = c->title + ": " + c->error;
            }
            if (state == Copy::State::done)
            {
                c->path = job.getProperty ("path", {}).toString();
                c->size = (juce::int64) job.getProperty ("size", 0);
                s.finished (id);
            }
            s.sendChangeMessage();
        });
    };

    auto started = client.post ("/api/jobs", request, 15000);
    if (! started.ok())
    {
        update (Copy::State::failed, -1, object ({ { "error", started.error } }));
        return;
    }

    const auto jobPath = "/api/jobs/" + started.body.getProperty ("id", {}).toString();
    int misses = 0;
    while (! closing)
    {
        juce::Thread::sleep (450);
        auto r = client.get (jobPath, 5000);
        if (! r.ok())
        {
            // Dub quit or restarted: its jobs are gone with it.
            if (++misses > 12 || r.status == 404)
            {
                update (Copy::State::failed, -1, object ({ { "error", "Lost touch with Dub while it was working." } }));
                return;
            }
            continue;
        }
        misses = 0;

        const auto state = r.body.getProperty ("state", {}).toString();
        const auto percent = r.body.getProperty ("percent", {}).isVoid() ? -1 : (int) r.body.getProperty ("percent", -1);
        if (state == "done")
        {
            update (Copy::State::done, 100, r.body);
            return;
        }
        if (state == "error")
        {
            update (Copy::State::failed, -1, r.body);
            return;
        }
        update (state == "converting" ? Copy::State::converting
              : state == "downloading" ? Copy::State::downloading
              : Copy::State::queued, percent, {});
    }
}

void Session::finished (int id)
{
    auto* c = find (id);
    if (c == nullptr)
        return;
    statusLine = "Done: " + c->file().getFileName() + ". Drag it onto a track.";
    switch (settings.after)
    {
        case After::reveal: reveal (id); break;
        case After::logic:  importIntoLogic (id); break;
        case After::save:   break;
    }
}

void Session::removeCopy (int id)
{
    if (auto* c = find (id); c != nullptr && preview.playingPath() == c->path)
        preview.stop();
    made.removeIf ([id] (const Copy& c) { return c.id == id; });
    sendChangeMessage();
}

void Session::reveal (int id)
{
    if (auto* c = find (id); c != nullptr && c->isDone())
    {
        if (c->file().existsAsFile())
            host::reveal (c->file());
        else
            say ("That file has moved or been deleted.");
    }
}

void Session::importIntoLogic (int id)
{
    auto* c = find (id);
    if (c == nullptr || ! c->isDone())
        return;
    const auto path = c->path;
    const auto name = c->file().getFileName();
    say ("Putting " + name + " into Logic...");
    pool.addJob ([this, path, name]
    {
        auto r = client.post ("/api/logic", object ({ { "path", path } }), 40000);
        const auto message = r.ok() ? "In Logic: " + name + ", on the selected track at the playhead."
                                    : r.error;
        onMessageThread ([message] (Session& s) { s.say (message); });
    });
}

void Session::togglePreview (int id)
{
    auto* c = find (id);
    if (c == nullptr || ! c->isDone())
        return;
    if (preview.isPlaying() && preview.playingPath() == c->path)
        preview.stop();
    else if (! preview.play (c->file()))
        say ("Couldn't play " + c->file().getFileName() + ".");
    sendChangeMessage();
}

// --------------------------------------------------------------- saving

void Session::changeListenerCallback (juce::ChangeBroadcaster*)
{
    auto xml = toXml()->toString();
    const juce::ScopedLock sl (savedLock);
    saved = std::move (xml);
}

juce::String Session::savedState() const
{
    const juce::ScopedLock sl (savedLock);
    return saved;
}

static const char* afterName (After a)
{
    return a == After::reveal ? "reveal" : a == After::logic ? "logic" : "save";
}

std::unique_ptr<juce::XmlElement> Session::toXml() const
{
    auto xml = std::make_unique<juce::XmlElement> ("Dub");
    xml->setAttribute ("version", DUB_VERSION);
    xml->setAttribute ("source", settings.source);
    xml->setAttribute ("format", settings.format);
    xml->setAttribute ("kbps", settings.kbps);
    xml->setAttribute ("rate", settings.rate);
    xml->setAttribute ("folder", settings.folder);
    xml->setAttribute ("after", afterName (settings.after));

    // Only finished files: a download in progress can't be resumed.
    for (auto& c : made)
    {
        if (! c.isDone())
            continue;
        auto* e = xml->createNewChildElement ("Copy");
        e->setAttribute ("title", c.title);
        e->setAttribute ("url", c.url);
        e->setAttribute ("format", c.format);
        e->setAttribute ("kbps", c.kbps);
        e->setAttribute ("rate", c.rate);
        e->setAttribute ("path", c.path);
        e->setAttribute ("size", juce::String (c.size));
    }
    return xml;
}

void Session::fromXml (const juce::XmlElement& xml)
{
    if (! xml.hasTagName ("Dub"))
        return;
    settings.source = xml.getStringAttribute ("source", "youtube") == "soundcloud" ? "soundcloud" : "youtube";
    settings.format = xml.getStringAttribute ("format", "mp3") == "wav" ? "wav" : "mp3";
    settings.kbps = xml.getIntAttribute ("kbps", 192);
    settings.rate = xml.getIntAttribute ("rate", 0);
    settings.folder = xml.getStringAttribute ("folder");
    const auto after = xml.getStringAttribute ("after");
    settings.after = after == "reveal" ? After::reveal : After::save;
   #if JUCE_MAC
    if (after == "logic")
        settings.after = After::logic;
   #endif

    made.clear();
    for (auto* e : xml.getChildWithTagNameIterator ("Copy"))
    {
        Copy c;
        c.id = nextId++;
        c.title = e->getStringAttribute ("title");
        c.url = e->getStringAttribute ("url");
        c.format = e->getStringAttribute ("format");
        c.kbps = e->getIntAttribute ("kbps");
        c.rate = e->getIntAttribute ("rate");
        c.path = e->getStringAttribute ("path");
        c.size = e->getStringAttribute ("size").getLargeIntValue();
        c.state = Copy::State::done;
        made.add (c);
    }
    sendChangeMessage();
}

} // namespace dub
