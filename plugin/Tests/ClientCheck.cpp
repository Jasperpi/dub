// dub_client_check: drives a running Dub app through the same client code the
// plug-in uses, so the plug-in's side of the API can be tested with no DAW.
//
//   dub_client_check                 ping, and check the API's error answers
//   dub_client_check --launch        open the Dub app first, like "Open Dub"
//   dub_client_check --search QUERY  also search SoundCloud and YouTube
//   dub_client_check --job URL DIR   also make a WAV of URL in DIR, at 48 kHz
//
// Exits non-zero on the first thing that isn't right.
#include "DubClient.h"
#include "HostActions.h"

#include <iostream>

namespace
{
    int failures = 0;

    void check (bool ok, const juce::String& what)
    {
        std::cout << (ok ? "ok    " : "FAIL  ") << what << std::endl;
        if (! ok)
            ++failures;
    }
}

int main (int argc, char* argv[])
{
    juce::StringArray args;
    for (int i = 1; i < argc; ++i)
        args.add (juce::String::fromUTF8 (argv[i]));

    check (dub::isDubLink ("https://www.youtube.com/watch?v=abc"), "a YouTube link is a link");
    check (dub::isDubLink ("https://on.soundcloud.com/xyz"), "a SoundCloud short link is a link");
    check (! dub::isDubLink ("lofi beats"), "words are a search");
    check (! dub::isDubLink ("https://example.com/youtube.com"), "another site isn't a link");
    check (dub::clock (187) == "3:07" && dub::clock (3723) == "1:02:03", "lengths read as clocks");

    dub::Client client;
    if (args.contains ("--launch"))
    {
        check (client.connect().isVoid(), "Dub isn't open yet");
        check (dub::host::launchDub(), "found the Dub app and opened it");
        for (int i = 0; i < 60 && client.connect().isVoid(); ++i)
            juce::Thread::sleep (500);
    }
    auto info = client.connect (1500);
    check (! info.isVoid(), "found Dub on port " + juce::String (client.getPort()));
    if (info.isVoid())
        return 1;
    std::cout << "      Dub " << info.getProperty ("version", "?").toString() << ", API "
              << info.getProperty ("api", 1).toString() << std::endl;
    check ((int) info.getProperty ("api", 1) >= 2, "Dub speaks API 2");

    auto empty = client.post ("/api/search", dub::object ({ { "query", "" } }));
    check (empty.status == 400 && empty.error.isNotEmpty(), "an empty search is refused: " + empty.error);
    auto badDir = client.post ("/api/jobs", dub::object ({ { "url", "https://soundcloud.com/a/b" }, { "dir", "relative/path" } }));
    check (badDir.status == 400, "a relative folder is refused: " + badDir.error);
    auto badRate = client.post ("/api/jobs", dub::object ({ { "url", "https://soundcloud.com/a/b" }, { "format", "wav" }, { "rate", 22050 } }));
    check (badRate.status == 400, "an unlisted sample rate is refused");
    auto noJob = client.get ("/api/jobs/nothing");
    check (noJob.status == 404, "an unknown job is a 404");

    if (auto i = args.indexOf ("--search"); i >= 0 && i + 1 < args.size())
    {
        for (auto* where : { "soundcloud", "youtube" })
        {
            auto r = client.post ("/api/search", dub::object ({ { "query", args[i + 1] }, { "source", where }, { "limit", 5 } }), 60000);
            auto* list = r.body.getProperty ("results", {}).getArray();
            const auto n = list != nullptr ? list->size() : 0;
            // YouTube often blocks data-centre machines, so only SoundCloud must work.
            if (juce::String (where) == "soundcloud")
                check (r.ok() && n > 0, juce::String ("search ") + where + ": " + juce::String (n) + " results " + r.error);
            else
                std::cout << "info  search youtube: " << (r.ok() ? juce::String (n) + " results" : r.error) << std::endl;
            if (n > 0)
                std::cout << "      first: " << list->getReference (0).getProperty ("title", "").toString()
                          << " <" << list->getReference (0).getProperty ("url", "").toString() << ">" << std::endl;
        }
    }

    if (auto i = args.indexOf ("--job"); i >= 0 && i + 2 < args.size())
    {
        auto started = client.post ("/api/jobs", dub::object ({ { "url", args[i + 1] }, { "format", "wav" },
                                                                { "kbps", 192 }, { "rate", 48000 }, { "dir", args[i + 2] } }));
        check (started.status == 202, "the job started " + started.error);
        const auto path = "/api/jobs/" + started.body.getProperty ("id", "").toString();
        juce::var job;
        for (int n = 0; n < 240; ++n)
        {
            juce::Thread::sleep (500);
            job = client.get (path).body;
            const auto state = job.getProperty ("state", "").toString();
            if (state == "done" || state == "error")
                break;
        }
        check (job.getProperty ("state", "").toString() == "done", "the job finished: " + job.getProperty ("error", "").toString());
        const juce::File made (job.getProperty ("path", "").toString());
        check (made.existsAsFile() && made.getParentDirectory() == juce::File (args[i + 2]),
               "the file is in the folder asked for: " + made.getFullPathName());
    }

    std::cout << (failures == 0 ? "All good." : juce::String (failures) + " failed.") << std::endl;
    return failures == 0 ? 0 : 1;
}
