#include "HostActions.h"

namespace dub::host
{

bool launchDub()
{
   #if JUCE_MAC
    // -g: in the background, so Logic keeps the focus. -b finds Dub wherever it is.
    juce::ChildProcess open;
    if (open.start (juce::StringArray { "/usr/bin/open", "-g", "-b", "com.jaspermeller.dub" }))
    {
        open.waitForProcessToFinish (5000);
        if (open.getExitCode() == 0)
            return true;
    }
    for (auto dir : { juce::File ("/Applications"),
                      juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Applications") })
    {
        auto app = dir.getChildFile ("Dub.app");
        if (app.isDirectory())
        {
            juce::ChildProcess byPath;
            return byPath.start (juce::StringArray { "/usr/bin/open", "-g", app.getFullPathName() });
        }
    }
    return false;
   #else
    return false;
   #endif
}

void reveal (const juce::File& file)
{
    file.revealToUser();
}

bool insideLogic()
{
    auto host = juce::File::getSpecialLocation (juce::File::hostApplicationPath).getFileName();
    return host.containsIgnoreCase ("Logic");
}

juce::String shortPath (const juce::String& path)
{
    auto home = juce::File::getSpecialLocation (juce::File::userHomeDirectory).getFullPathName();
    if (home.isNotEmpty() && path.startsWith (home))
        return "~" + path.substring (home.length());
    return path;
}

} // namespace dub::host
