#pragma once

#include <juce_core/juce_core.h>

namespace dub::host
{
    /** Where Dub's releases live, for "Get Dub". */
    inline const char* releasesUrl = "https://github.com/Jasperpi/dub/releases/latest";

    /** Opens the Dub app in the background. False if it isn't installed. */
    bool launchDub();

    /** Shows the file in Finder (or Explorer). */
    void reveal (const juce::File& file);

    /** True when the plug-in is running inside Logic Pro. */
    bool insideLogic();

    /** "~/Music/Samples" for a path in the home folder ("Music\\Samples" on Windows). */
    juce::String shortPath (const juce::String& path);
}
