#pragma once

#include "DubLook.h"
#include "PluginProcessor.h"

class CopyRow;

/** The plug-in's window: search or paste a link, pick the settings, make the
    file, then drag it onto a track (or send it straight into Logic). */
class DubEditor : public juce::AudioProcessorEditor,
                  public juce::DragAndDropContainer,
                  private juce::ChangeListener,
                  private juce::Timer
{
public:
    explicit DubEditor (DubProcessor&);
    ~DubEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    dub::Session& session;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void refresh();
    void downloadSelected();
    void chooseFolder();
    void setSource (const juce::String& source);
    void applySettingsToControls();

    struct ResultsModel : juce::ListBoxModel
    {
        explicit ResultsModel (DubEditor& e) : editor (e) {}
        int getNumRows() override;
        void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
        void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
        void returnKeyPressed (int row) override;
        void selectedRowsChanged (int) override;
        DubEditor& editor;
    };

    struct CopiesModel : juce::ListBoxModel
    {
        explicit CopiesModel (DubEditor& e) : editor (e) {}
        int getNumRows() override;
        void paintListBoxItem (int, juce::Graphics&, int, int, bool) override {}
        juce::Component* refreshComponentForRow (int row, bool selected, juce::Component* existing) override;
        DubEditor& editor;
    };

    dub::look::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    juce::TextButton openDub { "Open Dub" };
    juce::TextButton fromYouTube { "YouTube" }, fromSoundCloud { "SoundCloud" };
    juce::TextEditor query;
    juce::TextButton searchButton { "Search" };

    ResultsModel resultsModel { *this };
    juce::ListBox results { "Results", &resultsModel };

    juce::ComboBox format, kbps, rate, after;
    juce::TextButton chooseFolderButton { "Choose..." }, useDubFolder { "Use Dub's" };
    juce::TextButton make { "Make the file" };
    juce::ToggleButton keepOnTop { "Keep on top" };

    CopiesModel copiesModel { *this };
    juce::ListBox copies { "Your copies", &copiesModel };

    std::unique_ptr<juce::FileChooser> chooser;
    bool wasPlaying = false;

    // Painted areas, set in resized().
    juce::Rectangle<int> headerArea, linkArea, settingsLabels, folderArea, statusArea,
                         copiesHeading, resultsNoteArea, makeNoteArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DubEditor)
};
