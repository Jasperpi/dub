#include "PluginEditor.h"
#include "HostActions.h"

using namespace dub;

namespace
{
    constexpr int bitrates[] = { 64, 96, 128, 160, 192, 256, 320 };

    void quiet (juce::Button& b) { b.getProperties().set ("quiet", true); }

    bool isStandalone (const juce::AudioProcessor& p)
    {
        return p.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
    }
}

// ============================================================== a copy

/** One file in "Your copies": drag it out onto a track, play it, show it,
    or send it into Logic. */
class CopyRow : public juce::Component,
                public juce::SettableTooltipClient
{
public:
    explicit CopyRow (DubEditor& e) : editor (e)
    {
        for (auto* b : { &play, &show, &logic, &remove })
        {
            quiet (*b);
            addAndMakeVisible (b);
        }
       #if ! JUCE_MAC
        logic.setVisible (false);
       #endif
        remove.setTooltip ("Take it off this list (the file stays)");
        play.onClick = [this] { editor.session.togglePreview (id); };
        show.onClick = [this] { editor.session.reveal (id); };
        logic.onClick = [this] { editor.session.importIntoLogic (id); };
        remove.onClick = [this] { editor.session.removeCopy (id); };
    }

    void update (int newId)
    {
        id = newId;
        const auto* c = editor.session.copyWithId (id);
        const bool done = c != nullptr && c->isDone();
        const bool playing = done && editor.session.preview.isPlaying()
                             && editor.session.preview.playingPath() == c->path;
        play.setButtonText (playing ? "Stop" : "Play");
        for (auto* b : { &play, &show, &logic })
            b->setEnabled (done);
        setMouseCursor (done ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
        setTooltip (done ? "Drag onto a track, the timeline, or a folder" : juce::String());
        repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (4, 8);
        remove.setBounds (r.removeFromRight (30));
        r.removeFromRight (6);
        if (logic.isVisible())
        {
            logic.setBounds (r.removeFromRight (64));
            r.removeFromRight (6);
        }
        show.setBounds (r.removeFromRight (58));
        r.removeFromRight (6);
        play.setBounds (r.removeFromRight (58));
    }

    void paint (juce::Graphics& g) override
    {
        const auto* c = editor.session.copyWithId (id);
        if (c == nullptr)
            return;

        auto r = getLocalBounds();
        g.setColour (look::inkSoft);
        g.fillRect (r.removeFromBottom (1));

        const auto buttons = logic.isVisible() ? 240 : 170;
        auto text = r.withTrimmedRight (buttons).reduced (6, 5);

        // The grip: where to grab it.
        auto grip = text.removeFromLeft (16);
        if (c->isDone())
        {
            g.setColour (look::ink);
            for (int y = 0; y < 3; ++y)
                for (int x = 0; x < 2; ++x)
                    g.fillEllipse ((float) grip.getX() + 3 + x * 6, (float) grip.getCentreY() - 7 + y * 6, 3, 3);
        }
        text.removeFromLeft (4);

        g.setColour (look::ribbon);
        g.setFont (look::typed (15.0f, true));
        g.drawFittedText (c->title, text.removeFromTop (text.getHeight() / 2), juce::Justification::centredLeft, 1);

        juce::String meta = c->formatName();
        switch (c->state)
        {
            case Copy::State::queued:      meta << "  ·  waiting"; break;
            case Copy::State::downloading: meta << "  ·  downloading" << (c->percent >= 0 ? ", " + juce::String (c->percent) + "%" : juce::String()); break;
            case Copy::State::converting:  meta << "  ·  converting"; break;
            case Copy::State::failed:      meta << "  ·  " << c->error; break;
            case Copy::State::done:
                meta << "  ·  " << megabytes (c->size) << "  ·  " << c->file().getFileName();
                if (! c->file().existsAsFile())
                    meta << " (moved or deleted)";
                break;
        }
        g.setFont (look::typed (13.0f));
        g.setColour (c->state == Copy::State::failed ? look::red : look::ink);

        if (c->isWorking())
        {
            auto bar = text.removeFromRight (juce::jmin (140, text.getWidth() / 3)).reduced (0, 5);
            g.setColour (look::ink);
            g.drawRect (bar, 1);
            if (c->percent >= 0 && c->state == Copy::State::downloading)
                g.fillRect (bar.reduced (2).withWidth (bar.reduced (2).getWidth() * c->percent / 100));
            else
            {
                // Converting: stripes that move.
                const auto phase = (int) (juce::Time::getMillisecondCounter() / 40) % 10;
                juce::Graphics::ScopedSaveState s (g);
                g.reduceClipRegion (bar.reduced (2));
                for (int x = bar.getX() - 20 + phase; x < bar.getRight(); x += 10)
                    g.drawLine ((float) x, (float) bar.getBottom(), (float) x + 8, (float) bar.getY(), 2.0f);
            }
            text.removeFromRight (8);
            g.setColour (look::ink);
        }
        g.drawFittedText (meta, text, juce::Justification::centredLeft, 1);

        // The preview position, under the title.
        if (c->isDone() && editor.session.preview.playingPath() == c->path && editor.session.preview.isPlaying())
        {
            g.setColour (look::red);
            g.fillRect (getLocalBounds().removeFromBottom (3)
                            .withWidth ((int) (getWidth() * editor.session.preview.progress())));
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto* c = editor.session.copyWithId (id);
        if (dragging || c == nullptr || ! c->isDone() || e.getDistanceFromDragStart() < 5)
            return;
        if (! c->file().existsAsFile())
            return;
        dragging = true;
        // Out of the plug-in and onto a track in Logic, Live, FL, Reaper, Pro
        // Tools... or a timeline in Final Cut or Premiere, or a Finder window.
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ c->path }, false, this,
                                                                   [safe = SafePointer<CopyRow> (this)]
                                                                   {
                                                                       if (safe != nullptr)
                                                                           safe->dragging = false;
                                                                   });
    }

    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

    void mouseDoubleClick (const juce::MouseEvent&) override { editor.session.togglePreview (id); }

private:
    DubEditor& editor;
    int id = 0;
    bool dragging = false;
    juce::TextButton play { "Play" }, show { "Show" }, logic { "Logic" }, remove { "X" };
};

// ============================================================== models

int DubEditor::ResultsModel::getNumRows() { return editor.session.results().size(); }

void DubEditor::ResultsModel::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    const auto& list = editor.session.results();
    if (! juce::isPositiveAndBelow (row, list.size()))
        return;
    const auto& r = list.getReference (row);

    if (selected)
        g.fillAll (look::canaryDeep);
    g.setColour (look::inkSoft);
    g.fillRect (0, h - 1, w, 1);

    auto area = juce::Rectangle<int> (0, 0, w, h).reduced (10, 4);
    auto right = area.removeFromRight (64);
    g.setColour (look::ribbon);
    g.setFont (look::typed (14.0f));
    g.drawFittedText (clock (r.duration), right, juce::Justification::centredRight, 1);

    g.setFont (look::typed (15.0f, selected));
    g.drawFittedText (r.title, area.removeFromTop (area.getHeight() / 2 + 2), juce::Justification::centredLeft, 1);
    g.setColour (look::ink);
    g.setFont (look::printed (13.5f, false));
    g.drawFittedText (r.by.isNotEmpty() ? r.by + "  ·  " + r.source : r.source, area, juce::Justification::centredLeft, 1);
}

void DubEditor::ResultsModel::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    const auto& list = editor.session.results();
    if (juce::isPositiveAndBelow (row, list.size()) && editor.session.link() == Session::Link::connected)
        editor.session.download (list.getReference (row));
}

void DubEditor::ResultsModel::returnKeyPressed (int) { editor.downloadSelected(); }

void DubEditor::ResultsModel::selectedRowsChanged (int) { editor.refresh(); }

int DubEditor::CopiesModel::getNumRows() { return editor.session.copies().size(); }

juce::Component* DubEditor::CopiesModel::refreshComponentForRow (int row, bool, juce::Component* existing)
{
    const auto& list = editor.session.copies();
    if (! juce::isPositiveAndBelow (row, list.size()))
    {
        delete existing;
        return nullptr;
    }
    auto* rowComponent = dynamic_cast<CopyRow*> (existing);
    if (rowComponent == nullptr)
    {
        delete existing;
        rowComponent = new CopyRow (editor);
    }
    rowComponent->update (list.getReference (row).id);
    return rowComponent;
}

// ============================================================== editor

DubEditor::DubEditor (DubProcessor& p)
    : AudioProcessorEditor (p), session (p.getSession())
{
    setLookAndFeel (&lnf);

    quiet (fromYouTube);
    quiet (fromSoundCloud);
    for (auto* b : { &fromYouTube, &fromSoundCloud })
    {
        b->setClickingTogglesState (false);
        addAndMakeVisible (b);
    }
    fromYouTube.onClick = [this] { setSource ("youtube"); };
    fromSoundCloud.onClick = [this] { setSource ("soundcloud"); };

    query.setFont (look::typed (17.0f));
    query.setTextToShowWhenEmpty ("Search, or paste a YouTube or SoundCloud link", look::inkSoft);
    query.setIndents (10, 0);
    query.setJustification (juce::Justification::centredLeft);
    query.onReturnKey = [this] { session.submit (query.getText()); };
    addAndMakeVisible (query);

    searchButton.onClick = [this] { session.submit (query.getText()); };
    addAndMakeVisible (searchButton);

    results.setRowHeight (44);
    results.setMultipleSelectionEnabled (true);
    results.setOutlineThickness (0);
    addAndMakeVisible (results);

    format.addItem ("MP3", 1);
    format.addItem ("WAV", 2);
    for (int i = 0; i < (int) std::size (bitrates); ++i)
        kbps.addItem (juce::String (bitrates[i]) + " kbps", bitrates[i]);
    rate.addItem ("Keep the source's", 1);
    rate.addItem ("44.1 kHz", 44100);
    rate.addItem ("48 kHz", 48000);
    after.addItem ("Just save it", 1);
   #if JUCE_MAC
    after.addItem ("Show it in Finder", 2);
    after.addItem ("Put it into Logic", 3);
   #elif JUCE_WINDOWS
    after.addItem ("Show it in Explorer", 2);
   #else
    after.addItem ("Show it in its folder", 2);
   #endif
    for (auto* box : { &format, &kbps, &rate, &after })
        addAndMakeVisible (box);

    format.onChange = [this] { session.settings.format = format.getSelectedId() == 2 ? "wav" : "mp3"; session.settingsChanged(); };
    kbps.onChange = [this] { session.settings.kbps = kbps.getSelectedId(); session.settingsChanged(); };
    rate.onChange = [this] { session.settings.rate = rate.getSelectedId() > 1 ? rate.getSelectedId() : 0; session.settingsChanged(); };
    after.onChange = [this]
    {
        const auto id = after.getSelectedId();
        session.settings.after = id == 3 ? After::logic : id == 2 ? After::reveal : After::save;
        session.settingsChanged();
    };

    quiet (chooseFolderButton);
    quiet (useDubFolder);
    chooseFolderButton.onClick = [this] { chooseFolder(); };
    useDubFolder.onClick = [this] { session.settings.folder = {}; session.settingsChanged(); };
    addAndMakeVisible (chooseFolderButton);
    addAndMakeVisible (useDubFolder);

    make.onClick = [this] { downloadSelected(); };
    addAndMakeVisible (make);

    quiet (openDub);
    openDub.onClick = [this]
    {
        if (session.link() == Session::Link::tooOld || openDub.getButtonText() == "Get Dub")
            juce::URL (host::releasesUrl).launchInDefaultBrowser();
        else
            session.checkDub (true);
    };
    addChildComponent (openDub);

    copies.setRowHeight (52);
    copies.setOutlineThickness (0);
    copies.getViewport()->setScrollBarsShown (true, false);
    addAndMakeVisible (copies);

    if (isStandalone (p))
    {
        keepOnTop.onClick = [this]
        {
            if (auto* window = getTopLevelComponent())
                window->setAlwaysOnTop (keepOnTop.getToggleState());
        };
        addAndMakeVisible (keepOnTop);
    }

    applySettingsToControls();
    session.addChangeListener (this);

    setResizable (true, true);
    setResizeLimits (560, 560, 1600, 1400);
    setSize (780, 700);
    startTimerHz (12);
    refresh();
}

DubEditor::~DubEditor()
{
    session.removeChangeListener (this);
    setLookAndFeel (nullptr);
}

void DubEditor::setSource (const juce::String& source)
{
    session.settings.source = source;
    session.settingsChanged();
    if (query.getText().trim().isNotEmpty() && ! isDubLink (query.getText()))
        session.submit (query.getText());
}

void DubEditor::applySettingsToControls()
{
    const auto& s = session.settings;
    format.setSelectedId (s.format == "wav" ? 2 : 1, juce::dontSendNotification);
    kbps.setSelectedId (s.kbps, juce::dontSendNotification);
    if (kbps.getSelectedId() == 0)
        kbps.setSelectedId (192, juce::dontSendNotification);
    rate.setSelectedId (s.rate > 0 ? s.rate : 1, juce::dontSendNotification);
    after.setSelectedId (s.after == After::logic ? 3 : s.after == After::reveal ? 2 : 1, juce::dontSendNotification);
    if (after.getSelectedId() == 0)
        after.setSelectedId (1, juce::dontSendNotification);
}

void DubEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    applySettingsToControls();
    refresh();
}

void DubEditor::refresh()
{
    const auto link = session.link();
    const bool connected = link == Session::Link::connected;

    fromYouTube.setToggleState (session.settings.source == "youtube", juce::dontSendNotification);
    fromSoundCloud.setToggleState (session.settings.source == "soundcloud", juce::dontSendNotification);

    const bool wav = session.settings.format == "wav";
    kbps.setEnabled (! wav);
    rate.setEnabled (wav);

    openDub.setVisible (link == Session::Link::missing || link == Session::Link::tooOld);
    openDub.setButtonText (link == Session::Link::tooOld ? "Get Dub" : "Open Dub");
    searchButton.setEnabled (connected && ! session.isSearching());
    make.setEnabled (connected && results.getNumSelectedRows() > 0);
    useDubFolder.setEnabled (session.settings.folder.isNotEmpty());

    results.updateContent();
    if (results.getNumSelectedRows() == 0 && session.results().size() == 1)
        results.selectRow (0);
    copies.updateContent();
    repaint();
}

void DubEditor::timerCallback()
{
    // Moving parts: progress bars and the preview position.
    bool moving = session.preview.isPlaying();
    for (auto& c : session.copies())
        moving = moving || c.isWorking();
    if (moving)
        copies.repaint();

    // The preview reached the end: put "Play" back.
    if (wasPlaying && ! session.preview.isPlaying())
        copies.updateContent(), copies.repaint();
    wasPlaying = session.preview.isPlaying();
}

void DubEditor::downloadSelected()
{
    if (session.link() != Session::Link::connected)
        return;
    const auto& list = session.results();
    const auto rows = results.getSelectedRows();
    for (int i = 0; i < rows.size(); ++i)
        if (juce::isPositiveAndBelow (rows[i], list.size()))
            session.download (list.getReference (rows[i]));
}

void DubEditor::chooseFolder()
{
    auto start = session.settings.folder.isNotEmpty() ? juce::File (session.settings.folder)
               : session.dubFolder().isNotEmpty() ? juce::File (session.dubFolder())
               : juce::File::getSpecialLocation (juce::File::userMusicDirectory);
    chooser = std::make_unique<juce::FileChooser> ("Save Dub files to", start);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [safe = SafePointer<DubEditor> (this)] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr)
                                  return;
                              auto picked = fc.getResult();
                              if (picked.isDirectory())
                              {
                                  safe->session.settings.folder = picked.getFullPathName();
                                  safe->session.settingsChanged();
                              }
                          });
}

// ============================================================== drawing

void DubEditor::paint (juce::Graphics& g)
{
    g.fillAll (look::canary);

    // Header: the form's title, a heavy rule, the link to the app.
    auto h = headerArea;
    g.setColour (look::ink);
    g.setFont (look::printed (40.0f));
    g.drawText ("Dub", h.removeFromLeft (100), juce::Justification::bottomLeft);
    g.setFont (look::printed (15.0f, false));
    g.drawText ("YouTube and SoundCloud, into the session", h.removeFromLeft (320).withTrimmedBottom (4),
                juce::Justification::bottomLeft);
    g.fillRect (headerArea.getX(), headerArea.getBottom() + 4, headerArea.getWidth(), 3);

    juce::String linkText;
    auto linkColour = look::ribbon;
    switch (session.link())
    {
        case Session::Link::looking:   linkText = "Looking for Dub..."; break;
        case Session::Link::connected: linkText = "Connected to Dub " + session.dubVersion(); break;
        case Session::Link::missing:   linkText = "The Dub app isn't open."; linkColour = look::red; break;
        case Session::Link::tooOld:    linkText = "Dub " + session.dubVersion() + " is too old. Update it."; linkColour = look::red; break;
    }
    g.setColour (linkColour);
    g.setFont (look::typed (14.0f));
    g.drawFittedText (linkText, linkArea, juce::Justification::bottomRight, 2);

    // Results: a ruled box, and a line under it when there's news.
    g.setColour (look::ink);
    g.drawRect (results.getBounds().expanded (1), 2);
    g.setFont (look::typed (14.0f));
    auto note = session.resultsNote();
    if (note.isEmpty() && session.results().isEmpty() && ! session.isSearching())
        note = "Search for a song, or paste a link. Double-click a result to make the file.";
    if (note.isNotEmpty() && session.results().isEmpty())
    {
        g.setColour (session.isSearching() ? look::ribbon : look::inkSoft);
        g.drawFittedText (note, results.getBounds().reduced (18), juce::Justification::centred, 3);
    }

    // Labels over the settings, the way a form prints them over its boxes.
    g.setColour (look::ink);
    g.setFont (look::printed (12.5f));
    const juce::Component* boxes[] = { &format, &kbps, &rate, &after };
    const char* names[] = { "FORMAT", "MP3 BITRATE", "WAV SAMPLE RATE", "WHEN IT'S DONE" };
    for (int i = 0; i < 4; ++i)
        g.drawText (names[i], boxes[i]->getBounds().withY (settingsLabels.getY()).withHeight (settingsLabels.getHeight()),
                    juce::Justification::bottomLeft);

    auto f = folderArea;
    g.drawText ("SAVE TO", f.removeFromLeft (66), juce::Justification::centredLeft);
    g.setColour (look::ribbon);
    g.setFont (look::typed (15.0f));
    g.drawFittedText (session.destination(), f, juce::Justification::centredLeft, 1);

    // Quality note under the action, as on the app's form.
    g.setColour (look::ink);
    g.setFont (look::printed (13.5f, false));
    g.drawFittedText (session.settings.format == "wav"
                          ? "WAV is uncompressed, about 10 MB a minute. Pick your session's sample rate."
                          : "The sources top out near 160 kbps: higher only makes a bigger file.",
                      makeNoteArea, juce::Justification::centredLeft, 2, 1.0f);

    // The copies, below a perforation.
    const float dash[] = { 6.0f, 4.0f };
    g.setColour (look::inkSoft);
    g.drawDashedLine (juce::Line<float> ((float) copiesHeading.getX(), (float) copiesHeading.getY() - 6,
                                         (float) copiesHeading.getRight(), (float) copiesHeading.getY() - 6), dash, 2, 2.0f);
    auto ch = copiesHeading;
    g.setColour (look::ink);
    g.setFont (look::printed (22.0f));
    g.drawText ("Your copies", ch.removeFromLeft (150), juce::Justification::bottomLeft);
    g.setFont (look::printed (13.5f, false));
    g.drawFittedText ("Drag a finished file onto a track or timeline. Double-click to hear it here.",
                      ch.withTrimmedBottom (2), juce::Justification::bottomLeft, 1);
    if (session.copies().isEmpty())
    {
        g.setColour (look::inkSoft);
        g.setFont (look::typed (14.0f));
        g.drawFittedText ("Nothing made yet.", copies.getBounds().reduced (6), juce::Justification::topLeft, 1);
    }

    // Status strip.
    auto status = statusArea;
    g.setColour (look::ink);
    g.fillRect (status.removeFromTop (1));
    g.setColour (look::ribbon);
    g.setFont (look::typed (13.5f));
    g.drawFittedText (session.status(), status.withTrimmedLeft (2), juce::Justification::centredLeft, 1);
}

void DubEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 12);

    auto header = area.removeFromTop (52);
    headerArea = header;
    auto headerRight = header.removeFromRight (juce::jmin (300, header.getWidth() / 2));
    openDub.setBounds (headerRight.removeFromRight (96).removeFromBottom (28));
    headerRight.removeFromRight (8);
    linkArea = headerRight;
    area.removeFromTop (16);

    auto searchRow = area.removeFromTop (36);
    fromYouTube.setBounds (searchRow.removeFromLeft (86));
    searchRow.removeFromLeft (4);
    fromSoundCloud.setBounds (searchRow.removeFromLeft (104));
    searchRow.removeFromLeft (8);
    searchButton.setBounds (searchRow.removeFromRight (90));
    searchRow.removeFromRight (8);
    query.setBounds (searchRow);
    area.removeFromTop (10);

    statusArea = area.removeFromBottom (24);
    area.removeFromBottom (6);

    // What's left: results on top, copies below, settings between.
    const int fixed = 18 + 32 + 10 + 30 + 12 + 42 + 18 + 30;
    const int flexible = juce::jmax (160, area.getHeight() - fixed);
    results.setBounds (area.removeFromTop (flexible * 45 / 100).reduced (1));
    area.removeFromTop (8);

    settingsLabels = area.removeFromTop (18);
    auto settingsRow = area.removeFromTop (32);
    const int gap = 10, w = (settingsRow.getWidth() - 3 * gap) / 4;
    for (auto* box : { &format, &kbps, &rate, &after })
    {
        box->setBounds (settingsRow.removeFromLeft (w));
        settingsRow.removeFromLeft (gap);
    }
    area.removeFromTop (10);

    folderArea = area.removeFromTop (30);
    auto folderButtons = folderArea.removeFromRight (200);
    useDubFolder.setBounds (folderButtons.removeFromRight (94));
    folderButtons.removeFromRight (8);
    chooseFolderButton.setBounds (folderButtons.removeFromRight (94));
    folderArea.removeFromRight (8);
    area.removeFromTop (12);

    auto actionRow = area.removeFromTop (42);
    make.setBounds (actionRow.removeFromLeft (170));
    actionRow.removeFromLeft (14);
    if (keepOnTop.isVisible())
        keepOnTop.setBounds (actionRow.removeFromRight (120));
    makeNoteArea = actionRow;
    area.removeFromTop (18);

    copiesHeading = area.removeFromTop (30);
    area.removeFromTop (4);
    copies.setBounds (area);
}
