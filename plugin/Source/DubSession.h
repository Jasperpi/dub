#pragma once

#include "DubClient.h"

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>

namespace dub
{

/** A search result, or the one track a pasted link points to. */
struct Result
{
    juce::String title, by, url, source;
    double duration = 0;
};

/** A file Dub made (or is making) from this plug-in. */
struct Copy
{
    enum class State { queued, downloading, converting, done, failed };

    int id = 0;
    juce::String title, url, format, path, error;
    int kbps = 0, rate = 0, percent = -1;
    juce::int64 size = 0;
    State state = State::queued;

    bool isDone() const noexcept { return state == State::done; }
    bool isWorking() const noexcept { return state != State::done && state != State::failed; }
    juce::File file() const { return juce::File (path); }
    juce::String formatName() const;
};

/** What to do with a file once Dub has made it. */
enum class After { save, reveal, logic };

/** The choices on the plug-in's form. Saved with the DAW project. */
struct Settings
{
    juce::String source = "youtube";   // where to search: youtube or soundcloud
    juce::String format = "mp3";       // mp3 or wav
    int kbps = 192;                    // MP3 bitrate
    int rate = 0;                      // WAV sample rate; 0 keeps the source's
    juce::String folder;               // where files go; empty = the Dub app's folder
    After after = After::save;
};

/** Plays a finished file through the plug-in's output, to audition it in the DAW. */
class Preview
{
public:
    Preview();
    ~Preview();

    void prepare (double sampleRate, int blockSize);
    void release();

    /** Audio thread: adds the preview (if any) into the buffer. */
    void render (juce::AudioBuffer<float>& buffer, int startSample, int numSamples);

    bool play (const juce::File& file);   // message thread
    void stop();                          // message thread
    bool isPlaying() const { return transport.isPlaying(); }
    juce::String playingPath() const { return path; }
    double progress() const;

private:
    juce::AudioFormatManager formats;
    juce::TimeSliceThread thread { "Dub preview" };
    juce::AudioTransportSource transport;
    std::unique_ptr<juce::AudioFormatReaderSource> source;
    juce::AudioBuffer<float> scratch;
    juce::String path;
    std::atomic<bool> prepared { false };

    JUCE_DECLARE_NON_COPYABLE (Preview)
};

/** Everything the plug-in knows and does, kept by the processor so a download
    carries on while the plug-in's window is closed. Message thread only,
    except Preview::render. */
class Session : public juce::ChangeBroadcaster,
                private juce::ChangeListener,
                private juce::Timer
{
public:
    enum class Link { looking, connected, missing, tooOld };

    Session();
    ~Session() override;

    // ---- Dub, the app
    Link link() const noexcept { return linkState; }
    juce::String dubVersion() const { return version; }
    juce::String dubFolder() const { return appFolder; }
    /** Looks for Dub now; with launch, opens it when it isn't running. */
    void checkDub (bool launch = false);

    // ---- searching and links
    /** A link: reads its title. Anything else: searches settings.source. */
    void submit (const juce::String& text);
    const juce::Array<Result>& results() const noexcept { return found; }
    juce::String resultsNote() const { return note; }
    bool isSearching() const noexcept { return searching; }

    // ---- making files
    void download (const Result& r);
    const juce::Array<Copy>& copies() const noexcept { return made; }
    const Copy* copyWithId (int id) const;
    void removeCopy (int id);
    void importIntoLogic (int id);
    void reveal (int id);
    /** One line for the status strip: the last thing that happened. */
    juce::String status() const { return statusLine; }

    // ---- settings
    Settings settings;
    void settingsChanged() { sendChangeMessage(); }
    /** The folder files will go to, for display. */
    juce::String destination() const;

    // ---- saved with the project
    std::unique_ptr<juce::XmlElement> toXml() const;
    void fromXml (const juce::XmlElement& xml);
    /** toXml() as of the last change, safe to call from any thread. */
    juce::String savedState() const;

    Preview preview;
    void togglePreview (int id);

private:
    void timerCallback() override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    template <typename Fn> void onMessageThread (Fn&& fn);
    Copy* find (int id);
    void runJob (int id, juce::var request);
    void finished (int id);
    void say (const juce::String& text);

    Client client;
    juce::ThreadPool pool { juce::ThreadPoolOptions{}.withThreadName ("Dub").withNumberOfThreads (4) };
    std::atomic<bool> closing { false };

    Link linkState = Link::looking;
    bool checking = false;
    int tick = 0;
    juce::String version, appFolder;

    juce::Array<Result> found;
    juce::String note;
    bool searching = false;
    int searchTicket = 0;

    juce::Array<Copy> made;
    int nextId = 1;
    juce::String statusLine;

    juce::CriticalSection savedLock;
    juce::String saved;

    JUCE_DECLARE_WEAK_REFERENCEABLE (Session)
    JUCE_DECLARE_NON_COPYABLE (Session)
};

} // namespace dub
