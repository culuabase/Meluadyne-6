#include "PluginEditor.h"
#include <functional>

namespace {
constexpr float kMenuBarH = 26.0f;
constexpr float kToolbarH = 42.0f;
constexpr float kTrackRailW = 152.0f;
constexpr float kColTuneW = 22.0f;
constexpr float kColKeyW = 78.0f;
constexpr float kColClefW = 30.0f;
constexpr float kRulerW = kColTuneW + kColKeyW + kColClefW; // 130px 3-column ruler
constexpr float kTimeRulerH = 32.0f;
constexpr float kScrollBarSize = 16.0f;
constexpr float kBlobControlH = 88.0f;
constexpr float kMinMidiLimit = 28.0f;
constexpr float kMaxMidiLimit = 96.0f;
constexpr float kPi = 3.14159265358979323846f;

const char* kNoteNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
const char* kScaleShort[7] = { "Chrom", "Major", "Minor", "Pent M", "Pent m", "Harm m", "Dorian" };
const bool kIsBlackKey[12] = { false, true, false, true, false, false, true, false, true, false, true, false };

constexpr int kNumStripTools = 7; // Primary 7 tools matching web TopBar.tsx
const ToneBlobAudioProcessorEditor::ToolMode kStripOrder[kNumStripTools] = {
    ToneBlobAudioProcessorEditor::ToolMode::Main,
    ToneBlobAudioProcessorEditor::ToolMode::Pitch,
    ToneBlobAudioProcessorEditor::ToolMode::Formant,
    ToneBlobAudioProcessorEditor::ToolMode::Amplitude,
    ToneBlobAudioProcessorEditor::ToolMode::Timing,
    ToneBlobAudioProcessorEditor::ToolMode::Split,
    ToneBlobAudioProcessorEditor::ToolMode::Draw
};

constexpr int kNumPaletteTools = 14;
const ToneBlobAudioProcessorEditor::ToolMode kAllTools[kNumPaletteTools] = {
    ToneBlobAudioProcessorEditor::ToolMode::Main,       // 0
    ToneBlobAudioProcessorEditor::ToolMode::Pitch,      // 1
    ToneBlobAudioProcessorEditor::ToolMode::Formant,    // 2
    ToneBlobAudioProcessorEditor::ToolMode::Amplitude,  // 3
    ToneBlobAudioProcessorEditor::ToolMode::Timing,     // 4
    ToneBlobAudioProcessorEditor::ToolMode::Split,      // 5
    ToneBlobAudioProcessorEditor::ToolMode::Pan,        // 6
    ToneBlobAudioProcessorEditor::ToolMode::Modulation, // 7
    ToneBlobAudioProcessorEditor::ToolMode::Draw,       // 8
    ToneBlobAudioProcessorEditor::ToolMode::Fade,       // 9
    ToneBlobAudioProcessorEditor::ToolMode::Attack,     // 10
    ToneBlobAudioProcessorEditor::ToolMode::Zoom,       // 11
    ToneBlobAudioProcessorEditor::ToolMode::Drift,      // 12
    ToneBlobAudioProcessorEditor::ToolMode::Sibilant    // 13
};

const char* kToolLabels[kNumPaletteTools] = {
    "Main Tool (1)", "Pitch Tool (2)", "Formant Tool (3)", "Amplitude Tool (4)",
    "Time Tool (5)", "Note Separation (6)", "Scroll / Hand (H)", "Pitch Modulation (M)",
    "Brush Draw (7)", "Fade Tool (F)", "Attack Speed (A)", "Zoom Tool (Z)",
    "Pitch Drift (D)", "Sibilant Balance (S)"
};

const bool kToolHasSub[kNumPaletteTools] = {
    true, true, false, true, true, true, false, false, false, false, false, false, false, false
};

constexpr int kPaletteRows = 3;
constexpr int kPaletteCols = 6;
constexpr int kPaletteCell = 40;
const int kPaletteGrid[kPaletteRows][kPaletteCols] = {
    { 0,  1,  2,  3,  4,  5 },
    { 6,  7,  8,  9, 10, -1 },
    { 11, 12, -1, 13, -1, -1 }
};

} // namespace

// ============================================================================
// MelodyneLookAndFeel — flat crisp styling matching the web app
// ============================================================================

void MelodyneLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& button,
                                               const juce::Colour& /*bg*/,
                                               bool isHovered, bool isDown) {
    const auto r = button.getLocalBounds().toFloat().reduced(0.5f);
    const bool isMenu = button.getComponentID() == "menu";
    const bool isGhost = button.getComponentID() == "flatbtn";

    if (isMenu) {
        if (isHovered || isDown) {
            g.setColour(darkMode ? juce::Colour(0xff2a2e38) : juce::Colour(0xffd4d6db));
            g.fillRoundedRectangle(r, 2.0f);
        }
        return;
    }

    if (isGhost) {
        const juce::Colour base = darkMode
            ? (isDown ? juce::Colour(0xff2e3340) : isHovered ? juce::Colour(0xff2a2e38) : juce::Colour(0xff20232a))
            : (isDown ? juce::Colour(0xffd2d4da) : isHovered ? juce::Colour(0xffe8eaee) : juce::Colour(0xffdcdee2));
        g.setColour(base);
        g.fillRoundedRectangle(r, 2.0f);
        g.setColour(darkMode ? juce::Colour(0xff2f3440) : juce::Colour(0xffa7aab2));
        g.drawRoundedRectangle(r, 2.0f, 1.0f);
        return;
    }

    juce::Colour fill = darkMode ? juce::Colour(0xff20232a) : juce::Colour(0xffe8eaee);
    if (isDown) fill = darkMode ? juce::Colour(0xff303542) : juce::Colour(0xffd2d5dc);
    else if (isHovered) fill = darkMode ? juce::Colour(0xff2a2e38) : juce::Colour(0xffffffff);
    g.setColour(fill);
    g.fillRoundedRectangle(r, 2.0f);
    g.setColour(darkMode ? juce::Colour(0xff2f3440) : juce::Colour(0xff9fa3ab));
    g.drawRoundedRectangle(r, 2.0f, 1.0f);
}

void MelodyneLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& button,
                                         bool /*isHovered*/, bool /*isDown*/) {
    const bool isMenu = button.getComponentID() == "menu";
    g.setFont(juce::Font(isMenu ? 11.5f : 11.0f, isMenu ? juce::Font::plain : juce::Font::bold));
    const juce::Colour tc = darkMode ? juce::Colour(0xffcfd4de) : juce::Colour(0xff1c1f24);
    g.setColour(button.isEnabled() ? tc : tc.withAlpha(0.4f));
    g.drawFittedText(button.getButtonText(), button.getLocalBounds().reduced(2, 0),
                     juce::Justification::centred, 1);
}

void MelodyneLookAndFeel::drawComboBox(juce::Graphics& g, int width, int height, bool /*isDown*/,
                                       int /*bx*/, int /*by*/, int /*bw*/, int /*bh*/,
                                       juce::ComboBox& /*box*/) {
    const auto r = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
    g.setColour(darkMode ? juce::Colour(0xff14161a) : juce::Colour(0xffdcdde1));
    g.fillRoundedRectangle(r, 2.0f);
    g.setColour(darkMode ? juce::Colour(0xff2f3440) : juce::Colour(0xff9fa3ab));
    g.drawRoundedRectangle(r, 2.0f, 1.0f);

    // Subtle crisp downward chevron
    const float cx = static_cast<float>(width) - 10.5f;
    const float cy = static_cast<float>(height) * 0.5f;
    juce::Path arrow;
    arrow.startNewSubPath(cx - 3.0f, cy - 1.5f);
    arrow.lineTo(cx, cy + 2.0f);
    arrow.lineTo(cx + 3.0f, cy - 1.5f);
    g.setColour(darkMode ? juce::Colour(0xff9aa1b0) : juce::Colour(0xff434853));
    g.strokePath(arrow, juce::PathStrokeType(1.3f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
}

void MelodyneLookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label) {
    label.setBounds(6, 0, box.getWidth() - 20, box.getHeight());
    label.setFont(juce::Font(11.5f, juce::Font::plain));
    label.setColour(juce::Label::textColourId, darkMode ? juce::Colour(0xffe6e8ec) : juce::Colour(0xff1c1f24));
}

void MelodyneLookAndFeel::drawPopupMenuBackground(juce::Graphics& g, int width, int height) {
    g.fillAll(darkMode ? juce::Colour(0xff1c1f25) : juce::Colour(0xfff4f5f7));
    g.setColour(darkMode ? juce::Colour(0xff343946) : juce::Colour(0xff9da1aa));
    g.drawRect(0, 0, width, height, 1);
}

void MelodyneLookAndFeel::drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area,
                                            bool isSeparator, bool isActive, bool isHighlighted,
                                            bool isTicked, bool /*hasSub*/,
                                            const juce::String& text, const juce::String& shortcut,
                                            const juce::Drawable* /*icon*/, const juce::Colour* /*col*/) {
    if (isSeparator) {
        g.setColour(darkMode ? juce::Colour(0xff2a2e38) : juce::Colour(0xffd8dbe1));
        g.fillRect(area.reduced(8, 0).withHeight(1).withY(area.getCentreY()));
        return;
    }
    if (isHighlighted && isActive) {
        g.setColour(juce::Colour(0xffe67e32));
        g.fillRect(area.reduced(2, 1));
    }
    const juce::Colour tc = (isHighlighted && isActive)
        ? juce::Colours::white
        : (darkMode ? juce::Colour(0xffe6e8ec) : juce::Colour(0xff1a1d22));
    g.setColour(isActive ? tc : tc.withAlpha(0.45f));
    g.setFont(juce::Font(11.5f, juce::Font::plain));
    auto textArea = area.reduced(10, 0);
    if (isTicked) {
        g.drawText(juce::String::fromUTF8("\xe2\x9c\x93"), textArea.removeFromLeft(16), juce::Justification::centredLeft);
    }
    if (shortcut.isNotEmpty()) {
        g.setFont(juce::Font(10.0f, juce::Font::plain));
        g.drawText(shortcut, textArea.removeFromRight(62), juce::Justification::centredRight);
        g.setFont(juce::Font(11.5f, juce::Font::plain));
    }
    g.drawText(text, textArea, juce::Justification::centredLeft);
}

void MelodyneLookAndFeel::drawScrollbar(juce::Graphics& g, juce::ScrollBar& /*sb*/,
                                        int x, int y, int width, int height,
                                        bool isVertical, int thumbStart, int thumbSize,
                                        bool isOver, bool isDown) {
    g.setColour(darkMode ? juce::Colour(0xff15171c) : juce::Colour(0xffcfd2d7));
    g.fillRect(x, y, width, height);

    const auto thumb = isVertical
        ? juce::Rectangle<float>(static_cast<float>(x) + 2.0f, static_cast<float>(thumbStart) + 1.0f,
                                 static_cast<float>(width) - 4.0f, static_cast<float>(std::max(16, thumbSize)) - 2.0f)
        : juce::Rectangle<float>(static_cast<float>(thumbStart) + 1.0f, static_cast<float>(y) + 2.0f,
                                 static_cast<float>(std::max(16, thumbSize)) - 2.0f, static_cast<float>(height) - 4.0f);
    const juce::Colour c = (isDown || isOver)
        ? (darkMode ? juce::Colour(0xff525969) : juce::Colour(0xff7f8592))
        : (darkMode ? juce::Colour(0xff333846) : juce::Colour(0xff9ea3ae));
    g.setColour(c);
    g.fillRoundedRectangle(thumb, 3.0f);
}

// ============================================================================
// ToneBlobAudioProcessorEditor
// ============================================================================

ToneBlobAudioProcessorEditor::ToneBlobAudioProcessorEditor(ToneBlobAudioProcessor& p)
    : AudioProcessorEditor(&p),
      AudioProcessorEditorARAExtension(&p),
      audioProcessor(p) {
    setLookAndFeel(&lnf);
    setWantsKeyboardFocus(true);
    setResizable(true, true);
    setResizeLimits(720, 260, 2560, 1440);

    darkMode = p.editorDarkMode.load(std::memory_order_relaxed);
    isBypassed = p.editorBypassed.load(std::memory_order_relaxed);
    snapToScale = p.editorSnapToScale.load(std::memory_order_relaxed);
    lnf.darkMode = darkMode;

    const char* menuNames[5] = { "Settings", "Edit", "Algorithm", "Options", "Help" };
    for (int i = 0; i < 5; ++i) {
        menuBtns[i].setComponentID("menu");
        menuBtns[i].setButtonText(menuNames[i]);
        menuBtns[i].onClick = [this, i] { openMenuPopup(i); };
        addAndMakeVisible(menuBtns[i]);
    }

    auto initBtn = [this](juce::TextButton& b) {
        b.setComponentID("flatbtn");
        addAndMakeVisible(b);
    };
    initBtn(undoBtn);
    initBtn(redoBtn);
    initBtn(zoomOutBtn);
    initBtn(zoomInBtn);
    initBtn(fitBtn);

    undoBtn.onClick = [this] { undo(); };
    redoBtn.onClick = [this] { redo(); };
    zoomOutBtn.onClick = [this] { viewSpanSec = std::clamp(viewSpanSec * 1.38, 1.2, 120.0); updateScrollBars(); repaint(); };
    zoomInBtn.onClick  = [this] { viewSpanSec = std::clamp(viewSpanSec / 1.38, 1.2, 120.0); updateScrollBars(); repaint(); };
    fitBtn.onClick     = [this] { fitViewToClip(); repaint(); };

    keyBox.addItemList({"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"}, 1);
    scaleBox.addItemList({"Chromatic","Major","Minor","Pent Maj","Pent Min","Harm Min","Dorian"}, 1);
    addAndMakeVisible(keyBox);
    addAndMakeVisible(scaleBox);

    keyAtt   = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.apvts, "key", keyBox);
    scaleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(p.apvts, "scale", scaleBox);

    hScrollBar.setAutoHide(false);
    vScrollBar.setAutoHide(false);
    hScrollBar.addListener(this);
    vScrollBar.addListener(this);
    addAndMakeVisible(hScrollBar);
    addAndMakeVisible(vScrollBar);

    loadShortcuts();
    loadSettings();
    applyTheme();
    rebuildToolCursors();
    setMouseCursor(getActiveToolCursor());
    setSize(1120, 480);
    startTimerHz(24);
}

ToneBlobAudioProcessorEditor::~ToneBlobAudioProcessorEditor() {
    saveSettings();
    stopTimer();
    hScrollBar.removeListener(this);
    vScrollBar.removeListener(this);
    setLookAndFeel(nullptr);
}

void ToneBlobAudioProcessorEditor::visibilityChanged() {
    if (isVisible()) grabKeyboardFocus();
}

void ToneBlobAudioProcessorEditor::applyTheme() {
    lnf.darkMode = darkMode;
    keyBox.setColour(juce::ComboBox::textColourId, darkMode ? juce::Colour(0xffe6e8ec) : juce::Colour(0xff1c1f24));
    scaleBox.setColour(juce::ComboBox::textColourId, darkMode ? juce::Colour(0xffe6e8ec) : juce::Colour(0xff1c1f24));
    rebuildToolCursors();
    repaint();
}

void ToneBlobAudioProcessorEditor::rebuildToolCursors() {
    const int size = 26;
    const juce::Rectangle<float> iconRect(1.0f, 1.0f, 24.0f, 24.0f);
    for (int i = 0; i < 14; ++i) {
        const auto tool = static_cast<ToolMode>(i);
        if (tool == ToolMode::Main) {
            toolCursors[i] = juce::MouseCursor::NormalCursor;
            continue;
        }
        juce::Image img(juce::Image::ARGB, size, size, true);
        {
            juce::Graphics ig(img);
            // Crisp single-pass vector halo underneath dark charcoal stroke (matches toolCursors.ts 1-to-1)
            drawToolIcon(ig, tool, iconRect, juce::Colours::white.withAlpha(0.96f), 1.9f);
            drawToolIcon(ig, tool, iconRect, juce::Colour(0xff14161b), 0.0f);
        }
        const int hx = (tool == ToolMode::Draw) ? 4 : (tool == ToolMode::Zoom) ? 11 : 13;
        const int hy = (tool == ToolMode::Draw) ? 21 : (tool == ToolMode::Zoom) ? 11 : 13;
        toolCursors[i] = juce::MouseCursor(img, hx, hy);
    }
    // Crisp Cubase-style closed grabbing-hand (fist) cursor for middle-mouse & Pan dragging
    {
        juce::Image fimg(juce::Image::ARGB, size, size, true);
        juce::Graphics fg(fimg);
        juce::Path fist;
        // Rounded closed fist palm + 4 curled fingers
        fist.startNewSubPath(7.5f, 13.0f);
        fist.lineTo(7.5f, 11.2f);
        fist.cubicTo(7.5f, 9.6f, 9.9f, 9.6f, 9.9f, 11.2f);
        fist.lineTo(9.9f, 10.2f);
        fist.cubicTo(9.9f, 8.6f, 12.6f, 8.6f, 12.6f, 10.2f);
        fist.lineTo(12.6f, 9.8f);
        fist.cubicTo(12.6f, 8.2f, 15.3f, 8.2f, 15.3f, 9.8f);
        fist.lineTo(15.3f, 10.6f);
        fist.cubicTo(15.3f, 9.0f, 17.8f, 9.0f, 17.8f, 10.8f);
        fist.lineTo(17.8f, 15.5f);
        fist.cubicTo(17.8f, 18.8f, 15.8f, 20.4f, 12.8f, 20.4f);
        fist.cubicTo(9.5f, 20.4f, 7.2f, 18.5f, 6.2f, 15.2f);
        fist.cubicTo(5.6f, 13.4f, 6.8f, 12.0f, 7.5f, 13.0f);
        fist.closeSubPath();

        // White outer halo for crisp legibility on both light & dark canvas
        fg.setColour(juce::Colours::white.withAlpha(0.96f));
        fg.strokePath(fist, juce::PathStrokeType(3.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        // Solid white palm fill + dark charcoal outline
        fg.setColour(juce::Colours::white);
        fg.fillPath(fist);
        fg.setColour(juce::Colour(0xff14161b));
        fg.strokePath(fist, juce::PathStrokeType(1.45f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        // Curled finger knuckle creases
        fg.drawLine(9.9f, 11.2f, 9.9f, 14.3f, 1.15f);
        fg.drawLine(12.6f, 10.2f, 12.6f, 14.1f, 1.15f);
        fg.drawLine(15.3f, 10.6f, 15.3f, 14.2f, 1.15f);
        // Thumb tucked across front
        juce::Path thumb;
        thumb.startNewSubPath(7.4f, 13.6f);
        thumb.cubicTo(9.2f, 13.2f, 10.6f, 14.4f, 10.4f, 16.4f);
        fg.strokePath(thumb, juce::PathStrokeType(1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        grabbingHandCursor = juce::MouseCursor(fimg, 12, 14);
    }
    toolCursorsReady = true;
}

juce::MouseCursor ToneBlobAudioProcessorEditor::getActiveToolCursor() const {
    if (!toolCursorsReady) return juce::MouseCursor::NormalCursor;
    const int idx = std::clamp(static_cast<int>(activeTool), 0, 13);
    if (static_cast<ToolMode>(idx) == ToolMode::Main) return juce::MouseCursor::NormalCursor;
    return toolCursors[idx];
}

void ToneBlobAudioProcessorEditor::timerCallback() {
    bool needsRepaint = false;
    auto* src = getPrimaryARASource();
    if (src != nullptr) {
        if (src != lastPrimarySource) {
            lastPrimarySource = src;
            autoFitted = false;
            pendingAnalyze = !src->isAnalyzed;
            analyzeRetryCountdown = 0;
            selectedNoteIndices.clear();
            primarySelectedIndex = -1;
            hoveredNoteIndex = -1;
            voviousNoteIndex = -1;
            hoveredVoviousHandle = VoviousHandle::None;
            draftCurveNoteIndex = -1;
            draftCurveNodes.clear();
            draftCurveBackup.clear();
            dragCurveNodeIndex = -1;
            hoveredCurveNodeIndex = -1;
            hoveredCurveInsertNote = -1;
            hoveredDraftBtn = 0;
            hoverMergeLeftIdx = -1;
            hoverSplitNote = -1;
            undoStack.clear();
            redoStack.clear();
            editorPlayheadSample = 0;
            editorIsPlaying = false;
            src->editorSoloMode.store(soloMode, std::memory_order_relaxed);
            lastTimerHostPlaying = src->lastHostPlaying.load(std::memory_order_relaxed);
            needsRepaint = true;
        }
        hostBpm = std::clamp(src->lastHostBpm.load(std::memory_order_relaxed), 40.0, 240.0);
        if (pendingAnalyze && !src->isAnalyzed && !src->isAnalyzing) {
            if (analyzeRetryCountdown > 0) {
                --analyzeRetryCountdown;
            } else {
                src->analyzeFromHost();
                if (src->isAnalyzed) {
                    pendingAnalyze = false;
                    if (!src->detectedNotes.empty()) {
                        autoDetectKeyAndScale();
                        fitViewToClip();
                        autoFitted = true;
                    }
                    needsRepaint = true;
                } else {
                    // Host may not have granted sample access yet; retry cleanly in ~0.75s
                    analyzeRetryCountdown = 18;
                }
            }
        } else if (!autoFitted && src->isAnalyzed && !src->detectedNotes.empty()) {
            autoDetectKeyAndScale();
            fitViewToClip();
            autoFitted = true;
            needsRepaint = true;
        } else if (src->isAnalyzed && dragKind == DragKind::None && src->syncNotesToVisibleRanges()) {
            // Host trimmed, split, or expanded playback regions — keep editor notes & view synced
            draftCurveNoteIndex = -1;
            draftCurveNodes.clear();
            draftCurveBackup.clear();
            dragCurveNodeIndex = -1;
            hoveredCurveNodeIndex = -1;
            hoveredCurveInsertNote = -1;
            hoveredDraftBtn = 0;
            selectedNoteIndices.clear();
            primarySelectedIndex = -1;
            hoveredNoteIndex = -1;
            voviousNoteIndex = -1;
            hoveredVoviousHandle = VoviousHandle::None;
            fitViewToClip();
            needsRepaint = true;
        }
        // Hold-to-audition (~125ms press delay at 24Hz = 3 ticks)
        if (holdAuditionPending) {
            if (++holdAuditionTicks >= 3) {
                holdAuditionPending = false;
                if (noteAuditionEnabled && holdAuditionNoteIdx >= 0
                    && static_cast<size_t>(holdAuditionNoteIdx) < src->detectedNotes.size()) {
                    holdAuditionPlaying = true;
                    auditionNoteAt(holdAuditionNoteIdx);
                }
            }
        }
        const int64_t ph = src->lastPlayheadSample.load(std::memory_order_relaxed);
        const int64_t pph = src->previewPlayheadSample.load(std::memory_order_relaxed);
        const int bpmInt = static_cast<int>(std::round(hostBpm));
        const bool aud = src->auditionActiveFlag.load(std::memory_order_relaxed);
        const int audMode = src->auditionMode.load(std::memory_order_relaxed);
        const bool hostPlay = src->lastHostPlaying.load(std::memory_order_relaxed);
        const bool phraseActive = (aud && audMode == 2);

        if (hostPlay && !lastTimerHostPlaying && !soloMode && editorIsPlaying) {
            stopEditorPlayback();
            needsRepaint = true;
        }
        if (phraseActive) {
            if (pph >= 0) editorPlayheadSample = pph;
            editorIsPlaying = true;
        } else if (editorIsPlaying) {
            // Reached end or stopped cleanly — keep editorPlayheadSample right where it finished!
            if (pph >= 0) editorPlayheadSample = pph;
            editorIsPlaying = false;
            needsRepaint = true;
        }
        if (hostPlay && !editorIsPlaying && ph >= 0) {
            editorPlayheadSample = ph;
        }
        const size_t nCnt = src->detectedNotes.size();
        if (ph != lastTimerPh || pph != lastTimerPrevPh || bpmInt != lastTimerBpm
            || nCnt != lastTimerNoteCount || aud != lastTimerAudition || hostPlay != lastTimerHostPlaying) {
            lastTimerPh = ph;
            lastTimerPrevPh = pph;
            lastTimerBpm = bpmInt;
            lastTimerNoteCount = nCnt;
            lastTimerAudition = aud;
            lastTimerHostPlaying = hostPlay;
            needsRepaint = true;
        }
    }
    if (needsRepaint) repaint();
}

ToneBlobARAAudioSource* ToneBlobAudioProcessorEditor::getPrimaryARASource() const noexcept {
    if (!isARAEditorView()) return nullptr;
    if (auto* view = getARAEditorView()) {
        // Prefer the active Cubase selection so switching vocal events works immediately
        const auto& sel = view->getViewSelection();
        for (auto* reg : sel.getPlaybackRegions()) {
            if (reg != nullptr) {
                if (auto* mod = reg->getAudioModification()) {
                    if (auto* src = dynamic_cast<ToneBlobARAAudioSource*>(mod->getAudioSource())) return src;
                }
            }
        }
        for (auto* reg : sel.getEffectivePlaybackRegions()) {
            if (reg != nullptr) {
                if (auto* mod = reg->getAudioModification()) {
                    if (auto* src = dynamic_cast<ToneBlobARAAudioSource*>(mod->getAudioSource())) return src;
                }
            }
        }
        if (auto* dc = view->getDocumentController()) {
            if (auto* doc = dc->getDocument()) {
                const auto& sources = doc->getAudioSources();
                if (!sources.empty()) return dynamic_cast<ToneBlobARAAudioSource*>(sources[0]);
            }
        }
    }
    return nullptr;
}

void ToneBlobAudioProcessorEditor::syncNotesToAudio() {
    if (auto* src = getPrimaryARASource()) {
        src->publishNotesSnapshot();
    }
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getEditorPlotBounds() const noexcept {
    const float railW = (showTrackRail && !isCompactWidth) ? kTrackRailW : 0.0f;
    return juce::Rectangle<float>(
        railW + kRulerW,
        kMenuBarH + kToolbarH + kTimeRulerH,
        std::max(160.0f, static_cast<float>(getWidth()) - railW - kRulerW - kScrollBarSize),
        std::max(80.0f, static_cast<float>(getHeight()) - kMenuBarH - kToolbarH - kTimeRulerH - kScrollBarSize)
    );
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getBlobSliderRect() const noexcept {
    const auto plot = getEditorPlotBounds();
    const float h = std::min(kBlobControlH, std::max(0.0f, plot.getHeight()));
    return juce::Rectangle<float>(plot.getRight(), plot.getBottom() - h, kScrollBarSize, h);
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getCornerZoomRect() const noexcept {
    const auto plot = getEditorPlotBounds();
    return juce::Rectangle<float>(plot.getRight(), plot.getBottom(), kScrollBarSize, kScrollBarSize);
}

float ToneBlobAudioProcessorEditor::timeToScreenX(double sec, const juce::Rectangle<float>& plot) const noexcept {
    return plot.getX() + static_cast<float>(((sec - viewStartSec) / std::max(0.25, viewSpanSec)) * plot.getWidth());
}

double ToneBlobAudioProcessorEditor::screenXToTime(float x, const juce::Rectangle<float>& plot) const noexcept {
    return viewStartSec + ((static_cast<double>(x - plot.getX()) / std::max(1.0, static_cast<double>(plot.getWidth()))) * viewSpanSec);
}

float ToneBlobAudioProcessorEditor::midiToScreenY(float midi, const juce::Rectangle<float>& plot) const noexcept {
    return juce::jmap(midi, viewMinMidi, viewMaxMidi, plot.getBottom(), plot.getY());
}

float ToneBlobAudioProcessorEditor::screenYToMidi(float y, const juce::Rectangle<float>& plot) const noexcept {
    return juce::jmap(y, plot.getBottom(), plot.getY(), viewMinMidi, viewMaxMidi);
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getTrackToggleRect() const noexcept {
    return { 8.0f, kMenuBarH + 8.0f, 26.0f, 26.0f };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getPlayToggleRect() const noexcept {
    return { 242.0f, kMenuBarH + 8.0f, 26.0f, 26.0f };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getAuditionToggleRect() const noexcept {
    return { 272.0f, kMenuBarH + 8.0f, 26.0f, 26.0f };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getSoloToggleRect() const noexcept {
    return { 302.0f, kMenuBarH + 8.0f, 26.0f, 26.0f };
}

void ToneBlobAudioProcessorEditor::auditionNoteAt(int index, bool force) const noexcept {
    if (!force && !noteAuditionEnabled) return;
    auto* src = getPrimaryARASource();
    if (src == nullptr || index < 0 || static_cast<size_t>(index) >= src->detectedNotes.size()) return;
    const auto& b = src->detectedNotes[static_cast<size_t>(index)];
    if (b.endSample <= b.startSample) return;
    const float shift = isBypassed ? 0.0f : std::clamp(b.targetMidi - b.origMidi, -24.0f, 24.0f);
    const float formant = isBypassed ? 0.0f : b.formantShift;
    const float gain = isBypassed ? 0.0f : b.gainDb;
    src->triggerNoteAudition(b.startSample, b.endSample, shift, formant, gain);
}

void ToneBlobAudioProcessorEditor::stopEditorPlayback() {
    if (auto* src = getPrimaryARASource()) {
        const int64_t pph = src->previewPlayheadSample.load(std::memory_order_relaxed);
        if (pph >= 0) editorPlayheadSample = pph;
        src->stopAudition();
    }
    editorIsPlaying = false;
    repaint();
}

void ToneBlobAudioProcessorEditor::startEditorPlaybackFrom(int64_t sample) {
    auto* src = getPrimaryARASource();
    if (src == nullptr) return;
    const double sr = std::max(8000.0, src->getSampleRate());
    const int64_t safeStart = std::max<int64_t>(0, sample);
    double visStartSec = 0.0, visEndSec = 0.0;
    src->getVisibleTimeBounds(visStartSec, visEndSec);
    int64_t clipEnd = static_cast<int64_t>(std::llround(visEndSec * sr));
    if (!src->detectedNotes.empty()) {
        clipEnd = std::max(clipEnd, src->detectedNotes.back().endSample);
    }
    // Inside clip: play through end (+1.5s tail). Outside/past clip end: keep rolling silently for 30s like Melodyne!
    const int64_t endSamp = (safeStart < clipEnd - 64)
        ? (clipEnd + static_cast<int64_t>(sr * 1.5))
        : (safeStart + static_cast<int64_t>(sr * 30.0));
    editorPlayheadSample = safeStart;
    editorIsPlaying = true;
    src->triggerPhrasePreview(safeStart, endSamp);
    repaint();
}

void ToneBlobAudioProcessorEditor::toggleEditorPlayback() {
    if (editorIsPlaying) stopEditorPlayback();
    else startEditorPlaybackFrom(editorPlayheadSample);
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getModeToggleRect(int index) const noexcept {
    return { modeStripX + static_cast<float>(index) * 26.0f, kMenuBarH + 8.0f, 26.0f, 26.0f };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getToolButtonRect(int index) const noexcept {
    return { toolStripX + static_cast<float>(index) * 27.0f, kMenuBarH + 8.0f, 27.0f, 26.0f };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getMacroBtnRect(int index) const noexcept {
    // 0: Pitch, 1: Time, 2: Level, 3: Vibrato
    const float x = macroStripX + static_cast<float>(index) * 28.0f;
    return { x, kMenuBarH + 8.0f, 26.0f, 26.0f };
}

int ToneBlobAudioProcessorEditor::hitTestToolStrip(juce::Point<float> pt) const noexcept {
    for (int i = 0; i < kNumStripTools; ++i) {
        if (getToolButtonRect(i).contains(pt)) return i;
    }
    return -1;
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getPaletteBounds() const noexcept {
    const float w = static_cast<float>(kPaletteCols * kPaletteCell);
    const float h = static_cast<float>(kPaletteRows * kPaletteCell);
    const float px = std::clamp(paletteOrigin.x - 18.0f, 8.0f, std::max(8.0f, static_cast<float>(getWidth()) - w - 8.0f));
    const float py = std::clamp(paletteOrigin.y - 18.0f, 34.0f, std::max(34.0f, static_cast<float>(getHeight()) - h - 8.0f));
    return { px, py, w, h };
}

int ToneBlobAudioProcessorEditor::hitTestPaletteIndex(juce::Point<float> pt) const noexcept {
    const auto pb = getPaletteBounds();
    if (!pb.contains(pt)) return -1;
    const int c = std::clamp(static_cast<int>((pt.x - pb.getX()) / kPaletteCell), 0, kPaletteCols - 1);
    const int r = std::clamp(static_cast<int>((pt.y - pb.getY()) / kPaletteCell), 0, kPaletteRows - 1);
    return kPaletteGrid[r][c];
}

ToneBlobAudioProcessorEditor::ToolMode ToneBlobAudioProcessorEditor::hitTestPalette(juce::Point<float> pt) const noexcept {
    const int id = hitTestPaletteIndex(pt);
    if (id >= 0 && id < kNumPaletteTools) return kAllTools[id];
    return activeTool;
}

juce::String ToneBlobAudioProcessorEditor::formatMidiLabel(float midi) const {
    const int rounded = static_cast<int>(std::round(midi));
    const int pc = ((rounded % 12) + 12) % 12;
    const int oct = rounded / 12 - 1;
    const int cents = static_cast<int>(std::round((midi - static_cast<float>(rounded)) * 100.0f));
    const juce::String sign = cents >= 0 ? "+" : "";
    return juce::String(kNoteNames[pc]) + juce::String(oct) + " " + sign + juce::String(cents) + juce::String::fromUTF8("\xc2\xa2");
}

void ToneBlobAudioProcessorEditor::scrollBarMoved(juce::ScrollBar* bar, double newRangeStart) {
    if (bar == &hScrollBar) {
        viewStartSec = std::max(0.0, newRangeStart);
    } else if (bar == &vScrollBar) {
        const float span = viewMaxMidi - viewMinMidi;
        const float newTop = kMaxMidiLimit - static_cast<float>(newRangeStart);
        viewMaxMidi = std::clamp(newTop, kMinMidiLimit + span, kMaxMidiLimit);
        viewMinMidi = viewMaxMidi - span;
    }
    repaint();
}

void ToneBlobAudioProcessorEditor::updateScrollBars() noexcept {
    double minSec = 0.0;
    double maxSec = 10.0;
    if (auto* src = getPrimaryARASource()) {
        double vs = 0.0, ve = 0.0;
        if (src->getVisibleTimeBounds(vs, ve) && ve > vs) {
            minSec = std::max(0.0, vs - 0.5);
            maxSec = std::max(minSec + 2.0, ve + 0.5);
        } else {
            const double sr = std::max(8000.0, src->getSampleRate());
            maxSec = std::max(2.0, static_cast<double>(src->getSampleCount()) / sr);
        }
    }
    const double totalSec = std::max(2.0, maxSec - minSec);
    viewSpanSec = std::clamp(viewSpanSec, 1.2, totalSec);
    viewStartSec = std::clamp(viewStartSec, minSec, std::max(minSec, maxSec - viewSpanSec));
    hScrollBar.setRangeLimits(minSec, maxSec, juce::dontSendNotification);
    hScrollBar.setCurrentRange(viewStartSec, viewSpanSec, juce::dontSendNotification);

    const float vSpan = std::clamp(viewMaxMidi - viewMinMidi, 8.0f, kMaxMidiLimit - kMinMidiLimit);
    viewMaxMidi = std::clamp(viewMaxMidi, kMinMidiLimit + vSpan, kMaxMidiLimit);
    viewMinMidi = viewMaxMidi - vSpan;
    vScrollBar.setRangeLimits(0.0, static_cast<double>(kMaxMidiLimit - kMinMidiLimit), juce::dontSendNotification);
    vScrollBar.setCurrentRange(static_cast<double>(kMaxMidiLimit - viewMaxMidi), static_cast<double>(vSpan), juce::dontSendNotification);
}

void ToneBlobAudioProcessorEditor::fitViewToClip() noexcept {
    auto* src = getPrimaryARASource();
    if (src == nullptr || src->detectedNotes.empty()) {
        updateScrollBars();
        return;
    }
    const double sr = std::max(8000.0, src->getSampleRate());
    double vs = 0.0, ve = 0.0;
    const bool hasVis = src->getVisibleTimeBounds(vs, ve) && ve > vs;
    const double minSec = hasVis ? std::max(0.0, vs - 0.5) : 0.0;
    const double maxSec = hasVis ? std::max(minSec + 2.0, ve + 0.5)
                                 : std::max(2.0, static_cast<double>(src->getSampleCount()) / sr);
    const double totalSec = std::max(2.0, maxSec - minSec);
    const double firstSec = static_cast<double>(src->detectedNotes.front().startSample) / sr;
    const double lastSec = static_cast<double>(src->detectedNotes.back().endSample) / sr;
    float lo = 120.0f, hi = 0.0f;
    for (const auto& b : src->detectedNotes) {
        lo = std::min(lo, std::min(b.origMidi, b.targetMidi));
        hi = std::max(hi, std::max(b.origMidi, b.targetMidi));
    }
    viewMinMidi = std::max(kMinMidiLimit, std::floor(lo - 2.5f));
    viewMaxMidi = std::min(kMaxMidiLimit, std::ceil(hi + 2.5f));
    if (viewMaxMidi - viewMinMidi < 12.0f) {
        const float mid = 0.5f * (viewMinMidi + viewMaxMidi);
        viewMinMidi = std::max(kMinMidiLimit, mid - 6.0f);
        viewMaxMidi = std::min(kMaxMidiLimit, viewMinMidi + 12.0f);
    }
    const double contentSpan = std::max(3.5, lastSec - firstSec + 0.8);
    viewSpanSec = std::clamp(std::min(contentSpan, 8.5), 2.5, totalSec);
    viewStartSec = std::clamp(firstSec - 0.25, minSec, std::max(minSec, maxSec - viewSpanSec));
    updateScrollBars();
}

void ToneBlobAudioProcessorEditor::pushUndo() {
    auto* src = getPrimaryARASource();
    if (src == nullptr) return;
    undoStack.push_back(src->detectedNotes);
    if (undoStack.size() > 40) undoStack.erase(undoStack.begin());
    redoStack.clear();
}

void ToneBlobAudioProcessorEditor::undo() {
    auto* src = getPrimaryARASource();
    if (src == nullptr || undoStack.empty()) return;
    redoStack.push_back(src->detectedNotes);
    src->detectedNotes = undoStack.back();
    undoStack.pop_back();
    draftCurveNoteIndex = -1;
    draftCurveNodes.clear();
    draftCurveBackup.clear();
    dragCurveNodeIndex = -1;
    hoveredCurveNodeIndex = -1;
    hoveredCurveInsertNote = -1;
    hoveredDraftBtn = 0;
    selectedNoteIndices.clear();
    primarySelectedIndex = -1;
    hoveredNoteIndex = -1;
    voviousNoteIndex = -1;
    hoveredVoviousHandle = VoviousHandle::None;
    syncNotesToAudio();
    repaint();
}

void ToneBlobAudioProcessorEditor::redo() {
    auto* src = getPrimaryARASource();
    if (src == nullptr || redoStack.empty()) return;
    undoStack.push_back(src->detectedNotes);
    src->detectedNotes = redoStack.back();
    redoStack.pop_back();
    draftCurveNoteIndex = -1;
    draftCurveNodes.clear();
    draftCurveBackup.clear();
    dragCurveNodeIndex = -1;
    hoveredCurveNodeIndex = -1;
    hoveredCurveInsertNote = -1;
    hoveredDraftBtn = 0;
    selectedNoteIndices.clear();
    primarySelectedIndex = -1;
    hoveredNoteIndex = -1;
    voviousNoteIndex = -1;
    hoveredVoviousHandle = VoviousHandle::None;
    syncNotesToAudio();
    repaint();
}

void ToneBlobAudioProcessorEditor::openMenuPopup(int menuIndex) {
    juce::PopupMenu m;
    const auto params = audioProcessor.readPitchParams();
    auto* srcCheck = getPrimaryARASource();
    const bool hasNotes = (srcCheck != nullptr && !srcCheck->detectedNotes.empty());
    const bool hasSel = !selectedNoteIndices.empty();

    if (menuIndex == 0) {
        // Settings menu (Melodyne / Vovious style preferences — persisted across sessions)
        m.addSectionHeader("Display & Layout");
        m.addItem(1, "Show Track List", true, showTrackRail);
        m.addItem(37, juce::String::fromUTF8("Show Original Notes (Gray)"), true, showOriginalNotes);
        m.addItem(33, darkMode ? "Dark Studio Theme" : "Classic Light Theme", true, darkMode);
        m.addItem(53, juce::String::fromUTF8("M\u00e0u s\u1eafc, S\u00e1ng t\u1ed1i & T\u01b0\u01a1ng ph\u1ea3n..."));
        m.addItem(2, "Fit View to Vocal", hasNotes);
        m.addSeparator();
        m.addSectionHeader("Playback & Editing");
        m.addItem(36, "Note Audition Sound", true, noteAuditionEnabled);
        m.addItem(50, "Solo Vocal Mode (S)", true, soloMode);
        m.addItem(51, "Snap to Scale Grid (#)", true, snapToScale);
        m.addSeparator();
        m.addSectionHeader("Audio Analysis");
        m.addItem(38, "Auto-Detect Key & Scale", hasNotes);
        m.addItem(3, "Re-analyze Audio Clip", srcCheck != nullptr);
        m.addSeparator();
        m.addItem(35, "Keyboard Shortcuts...");
        m.addItem(52, "Reset UI Settings to Default");
    } else if (menuIndex == 1) {
        // Edit menu (Melodyne 5 + Vovious workflow)
        m.addItem(10, "Undo\tCtrl+Z", !undoStack.empty());
        m.addItem(11, "Redo\tCtrl+Y", !redoStack.empty());
        m.addSeparator();

        juce::PopupMenu selMenu;
        selMenu.addItem(12, "Select All Notes\tCtrl+A", hasNotes);
        selMenu.addItem(60, "Select None", hasSel);
        selMenu.addItem(61, "Invert Selection", hasNotes);
        selMenu.addItem(62, "Select Out-of-Scale Notes", hasNotes && params.scale != toneblob::ScaleType::Chromatic);
        selMenu.addItem(63, "Select Unedited Notes", hasNotes);
        m.addSubMenu("Select", selMenu);
        m.addSeparator();

        m.addItem(13, "Snap to Scale / Semitone", hasNotes);
        m.addItem(64, "Transpose +1 Semitone", hasNotes);
        m.addItem(65, "Transpose -1 Semitone", hasNotes);
        m.addItem(66, "Transpose +1 Octave (+12 st)", hasNotes);
        m.addItem(67, "Transpose -1 Octave (-12 st)", hasNotes);
        m.addSeparator();
        m.addItem(14, "Flatten Drift & Vibrato (0%)", hasNotes);
        m.addItem(68, "Restore Natural Drift & Vibrato (100%)", hasNotes);
        m.addItem(16, "Clear Custom Pitch Curve", hasNotes);
        m.addSeparator();
        m.addItem(69, "Split Note at Playhead", hasNotes);
        m.addItem(70, "Merge Selected Adjacent Notes", selectedNoteIndices.size() >= 2);
        m.addSeparator();

        juce::PopupMenu rstMenu;
        rstMenu.addItem(71, "Reset Pitch Only", hasNotes);
        rstMenu.addItem(72, "Reset Formant & Level Only", hasNotes);
        rstMenu.addItem(73, "Reset Timing Only", hasNotes);
        rstMenu.addItem(74, "Reset Expression (Drift/Vib/Curve)", hasNotes);
        rstMenu.addSeparator();
        rstMenu.addItem(15, "Reset All Notes to Original", hasNotes);
        m.addSubMenu("Reset Edits", rstMenu);
        m.addSeparator();
        m.addItem(75, "Delete Selected Notes\tDel", hasSel);
    } else if (menuIndex == 2) {
        const int alg = audioProcessor.algorithmMode.load(std::memory_order_relaxed);
        m.addItem(20, "Melodic (Vocal)", true, alg == 0);
        m.addItem(21, "Universal", true, alg == 1);
        m.addItem(22, "Percussive", true, alg == 2);
    } else if (menuIndex == 3) {
        m.addItem(30, "Correct Pitch Macro...", hasNotes);
        m.addItem(34, "Quantize Time Macro...", hasNotes);
        m.addItem(31, "Note Leveling Macro...", hasNotes);
        m.addItem(32, "Tail Vibrato Generator...", hasNotes);
        m.addSeparator();
        m.addItem(38, "Auto-Detect Key & Scale", hasNotes);
        m.addItem(33, darkMode ? "Switch to Classic Light Theme" : "Switch to Dark Studio Theme");
        m.addItem(53, juce::String::fromUTF8("M\u00e0u s\u1eafc, S\u00e1ng t\u1ed1i & T\u01b0\u01a1ng ph\u1ea3n..."));
        m.addSeparator();
        m.addItem(35, "Keyboard Shortcuts...");
    } else {
        m.addItem(40, "MeLuadyne v1.2.6 (ARA2 VST3)", false);
        m.addSeparator();
        m.addItem(41, "Space (Solo OFF): Play/Stop with Cubase music", false);
        m.addItem(48, "Space (Solo ON - S): Solo vocal inside VST3", false);
        m.addItem(43, "Double-click empty space: Play from point / Stop", false);
        m.addItem(49, "Split tool: Double-click note to cut, seam to merge", false);
        m.addItem(42, "Double-click note: Snap to Scale / Chromatic", false);
        m.addItem(44, "Right-click hold + drag: Quick Tool Palette", false);
        m.addItem(45, "Alt + Drag pitch: Free Micro-Pitch (cents)", false);
        m.addItem(46, "Ctrl/Cmd + Wheel: Zoom Time  |  Shift + Wheel: Scroll", false);
        m.addItem(47, "Middle-mouse drag: Pan Canvas", false);
    }

    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&menuBtns[menuIndex]), [this, params](int res) {
        if (res == 0) return;
        auto* src = getPrimaryARASource();
        auto clearDraftAndHover = [this]() {
            draftCurveNoteIndex = -1;
            draftCurveNodes.clear();
            draftCurveBackup.clear();
            dragCurveNodeIndex = -1;
            hoveredCurveNodeIndex = -1;
            hoveredCurveInsertNote = -1;
            hoveredDraftBtn = 0;
            voviousNoteIndex = -1;
            hoveredVoviousHandle = VoviousHandle::None;
            hoverMergeLeftIdx = -1;
            hoverSplitNote = -1;
        };
        auto matchesTarget = [this](size_t i) {
            return selectedNoteIndices.empty() || selectedNoteIndices.count(static_cast<int>(i)) > 0;
        };

        if (res == 1) { showTrackRail = !showTrackRail; saveSettings(); resized(); repaint(); }
        else if (res == 2) { fitViewToClip(); repaint(); }
        else if (res == 3 && src) {
            src->isAnalyzed = false;
            autoFitted = false;
            pendingAnalyze = true;
            analyzeRetryCountdown = 0;
            selectedNoteIndices.clear();
            primarySelectedIndex = -1;
            undoStack.clear();
            redoStack.clear();
            clearDraftAndHover();
            repaint();
        } else if ((res == 20 || res == 21 || res == 22) && src) {
            audioProcessor.algorithmMode.store(res - 20, std::memory_order_relaxed);
            src->isAnalyzed = false;
            autoFitted = false;
            pendingAnalyze = true;
            analyzeRetryCountdown = 0;
            selectedNoteIndices.clear();
            primarySelectedIndex = -1;
            undoStack.clear();
            redoStack.clear();
            clearDraftAndHover();
            repaint();
        } else if (res == 10) undo();
        else if (res == 11) redo();
        else if (res == 12 && src) {
            selectedNoteIndices.clear();
            for (int i = 0; i < static_cast<int>(src->detectedNotes.size()); ++i) selectedNoteIndices.insert(i);
            primarySelectedIndex = src->detectedNotes.empty() ? -1 : 0;
            repaint();
        } else if (res == 60) {
            selectedNoteIndices.clear();
            primarySelectedIndex = -1;
            voviousNoteIndex = -1;
            repaint();
        } else if (res == 61 && src) {
            std::set<int> next;
            for (int i = 0; i < static_cast<int>(src->detectedNotes.size()); ++i) {
                if (selectedNoteIndices.count(i) == 0) next.insert(i);
            }
            selectedNoteIndices = std::move(next);
            primarySelectedIndex = selectedNoteIndices.empty() ? -1 : *selectedNoteIndices.begin();
            repaint();
        } else if (res == 62 && src) {
            selectedNoteIndices.clear();
            for (int i = 0; i < static_cast<int>(src->detectedNotes.size()); ++i) {
                const auto& b = src->detectedNotes[static_cast<size_t>(i)];
                if (!b.isSibilant && !toneblob::OfflinePitchEngine::isMidiInScale(static_cast<int>(std::round(b.targetMidi)), params.keyRoot, params.scale)) {
                    selectedNoteIndices.insert(i);
                }
            }
            primarySelectedIndex = selectedNoteIndices.empty() ? -1 : *selectedNoteIndices.begin();
            repaint();
        } else if (res == 63 && src) {
            selectedNoteIndices.clear();
            for (int i = 0; i < static_cast<int>(src->detectedNotes.size()); ++i) {
                const auto& b = src->detectedNotes[static_cast<size_t>(i)];
                const bool edited = std::abs(b.targetMidi - b.origMidi) > 0.05f
                    || std::abs(b.driftPct - 100.0f) > 0.5f
                    || std::abs(b.modulationPct - 100.0f) > 0.5f
                    || std::abs(b.formantShift) > 0.05f
                    || std::abs(b.gainDb) > 0.05f
                    || !b.customCurve.empty();
                if (!edited) selectedNoteIndices.insert(i);
            }
            primarySelectedIndex = selectedNoteIndices.empty() ? -1 : *selectedNoteIndices.begin();
            repaint();
        } else if (res == 13 && src) {
            pushUndo();
            for (size_t i = 0; i < src->detectedNotes.size(); ++i) {
                if (!matchesTarget(i)) continue;
                auto& b = src->detectedNotes[i];
                if (!b.isSibilant) {
                    b.targetMidi = snapToScale
                        ? toneblob::OfflinePitchEngine::snapToScale(b.origMidi, params.keyRoot, params.scale)
                        : std::round(b.origMidi);
                }
            }
            syncNotesToAudio();
            repaint();
        } else if ((res == 64 || res == 65 || res == 66 || res == 67) && src) {
            const float delta = (res == 64) ? 1.0f : (res == 65) ? -1.0f : (res == 66) ? 12.0f : -12.0f;
            pushUndo();
            for (size_t i = 0; i < src->detectedNotes.size(); ++i) {
                if (!matchesTarget(i)) continue;
                auto& b = src->detectedNotes[i];
                if (!b.isSibilant) b.targetMidi = std::clamp(b.targetMidi + delta, kMinMidiLimit, kMaxMidiLimit);
            }
            syncNotesToAudio();
            repaint();
        } else if (res == 14 && src) {
            pushUndo();
            for (size_t i = 0; i < src->detectedNotes.size(); ++i) {
                if (!matchesTarget(i)) continue;
                src->detectedNotes[i].driftPct = 0.0f;
                src->detectedNotes[i].modulationPct = 0.0f;
            }
            syncNotesToAudio();
            repaint();
        } else if (res == 68 && src) {
            pushUndo();
            for (size_t i = 0; i < src->detectedNotes.size(); ++i) {
                if (!matchesTarget(i)) continue;
                src->detectedNotes[i].driftPct = 100.0f;
                src->detectedNotes[i].modulationPct = 100.0f;
            }
            syncNotesToAudio();
            repaint();
        } else if (res == 16 && src) {
            pushUndo();
            for (size_t i = 0; i < src->detectedNotes.size(); ++i) {
                if (matchesTarget(i)) src->detectedNotes[i].customCurve.clear();
            }
            clearDraftAndHover();
            syncNotesToAudio();
            repaint();
        } else if (res == 69 && src) {
            // Split the note under editorPlayheadSample cleanly (with proportional contour & curve slicing)
            const double sr = std::max(8000.0, src->getSampleRate());
            const int64_t ph = editorPlayheadSample;
            const int64_t minHalf = static_cast<int64_t>(sr * 0.02);
            int targetIdx = -1;
            for (size_t i = 0; i < src->detectedNotes.size(); ++i) {
                const auto& b = src->detectedNotes[i];
                if (ph > b.startSample + minHalf && ph < b.endSample - minHalf) {
                    targetIdx = static_cast<int>(i);
                    break;
                }
            }
            if (targetIdx >= 0) {
                auto& b = src->detectedNotes[static_cast<size_t>(targetIdx)];
                const float frac = std::clamp(
                    static_cast<float>(ph - b.startSample) / static_cast<float>(std::max<int64_t>(1, b.endSample - b.startSample)),
                    0.10f, 0.90f
                );
                pushUndo();
                auto sampleVec = [](const std::vector<float>& v, float t, float fallback) -> float {
                    if (v.empty()) return fallback;
                    if (v.size() == 1) return v[0];
                    const float f = std::clamp(t, 0.0f, 1.0f) * static_cast<float>(v.size() - 1);
                    const size_t i0 = static_cast<size_t>(f);
                    const size_t i1 = std::min(v.size() - 1, i0 + 1);
                    const float u = f - static_cast<float>(i0);
                    return v[i0] * (1.0f - u) + v[i1] * u;
                };
                auto sliceVec = [&](const std::vector<float>& v, float t0, float t1, int outCount, float fallback) {
                    std::vector<float> out(static_cast<size_t>(outCount));
                    for (int k = 0; k < outCount; ++k) {
                        const float u = outCount > 1 ? static_cast<float>(k) / static_cast<float>(outCount - 1) : 0.0f;
                        out[static_cast<size_t>(k)] = sampleVec(v, t0 + (t1 - t0) * u, fallback);
                    }
                    return out;
                };
                auto meanOf = [](const std::vector<float>& v) -> float {
                    if (v.empty()) return 0.0f;
                    float s = 0.0f;
                    for (float x : v) s += x;
                    return s / static_cast<float>(v.size());
                };
                auto sliceCurveHalf = [](const std::vector<toneblob::CurveNode>& srcCurve, float t0, float t1, float shiftOff) {
                    std::vector<toneblob::CurveNode> out;
                    if (srcCurve.size() < 2) return out;
                    const float span = std::max(0.01f, t1 - t0);
                    bool h0 = false, h1 = false;
                    const float v0 = toneblob::OfflinePitchEngine::evaluateCustomCurve(srcCurve, t0, h0);
                    const float v1 = toneblob::OfflinePitchEngine::evaluateCustomCurve(srcCurve, t1, h1);
                    if (h0) out.push_back({ 0.0f, std::clamp(v0 - shiftOff, -6.0f, 6.0f) });
                    for (const auto& nd : srcCurve) {
                        if (nd.t <= t0 + 0.005f || nd.t >= t1 - 0.005f) continue;
                        out.push_back({ std::clamp((nd.t - t0) / span, 0.0f, 1.0f), std::clamp(nd.offset - shiftOff, -6.0f, 6.0f) });
                    }
                    if (h1) out.push_back({ 1.0f, std::clamp(v1 - shiftOff, -6.0f, 6.0f) });
                    std::sort(out.begin(), out.end(), [](const auto& x, const auto& y) { return x.t < y.t; });
                    return out.size() >= 2 ? out : std::vector<toneblob::CurveNode>{};
                };

                const int64_t splitSample = ph;
                const int64_t origSplit = b.origStartSample + static_cast<int64_t>(static_cast<double>(b.origEndSample - b.origStartSample) * frac);
                const auto origPeaks = b.envPeaks;
                const auto origContour = b.contour;
                const auto origCurve = b.customCurve;
                auto leftCont = sliceVec(origContour, 0.0f, frac, std::clamp(static_cast<int>(std::round(std::max<size_t>(16, origContour.size()) * frac)), 12, 200), 0.0f);
                auto rightCont = sliceVec(origContour, frac, 1.0f, std::clamp(static_cast<int>(std::round(std::max<size_t>(16, origContour.size()) * (1.0f - frac))), 12, 200), 0.0f);
                const float leftAvg = meanOf(leftCont);
                const float rightAvg = meanOf(rightCont);
                for (float& v : leftCont) v = std::clamp(v - leftAvg, -6.0f, 6.0f);
                for (float& v : rightCont) v = std::clamp(v - rightAvg, -6.0f, 6.0f);

                toneblob::NoteBlob right = b;
                b.endSample = splitSample;
                b.origEndSample = origSplit;
                b.origMidi += leftAvg;
                b.targetMidi += leftAvg;
                b.envPeaks = sliceVec(origPeaks, 0.0f, frac, std::clamp(static_cast<int>(std::round(std::max<size_t>(16, origPeaks.size()) * frac)), 16, 48), 0.6f);
                b.contour = std::move(leftCont);
                b.customCurve = sliceCurveHalf(origCurve, 0.0f, frac, leftAvg);

                right.startSample = splitSample;
                right.origStartSample = origSplit;
                right.origMidi += rightAvg;
                right.targetMidi += rightAvg;
                right.envPeaks = sliceVec(origPeaks, frac, 1.0f, std::clamp(static_cast<int>(std::round(std::max<size_t>(16, origPeaks.size()) * (1.0f - frac))), 16, 48), 0.6f);
                right.contour = std::move(rightCont);
                right.customCurve = sliceCurveHalf(origCurve, frac, 1.0f, rightAvg);

                src->detectedNotes.insert(src->detectedNotes.begin() + targetIdx + 1, right);
                selectedNoteIndices.clear();
                selectedNoteIndices.insert(targetIdx);
                primarySelectedIndex = targetIdx;
                clearDraftAndHover();
                syncNotesToAudio();
                repaint();
            }
        } else if (res == 70 && src && selectedNoteIndices.size() >= 2) {
            // Merge adjacent selected notes from right to left so indices stay valid
            std::vector<int> sorted(selectedNoteIndices.begin(), selectedNoteIndices.end());
            const double sr = std::max(8000.0, src->getSampleRate());
            for (int k = static_cast<int>(sorted.size()) - 2; k >= 0; --k) {
                const int leftI = sorted[static_cast<size_t>(k)];
                const int rightI = sorted[static_cast<size_t>(k + 1)];
                if (rightI == leftI + 1 && static_cast<size_t>(rightI) < src->detectedNotes.size()) {
                    const double gapSec = static_cast<double>(src->detectedNotes[static_cast<size_t>(rightI)].startSample
                        - src->detectedNotes[static_cast<size_t>(leftI)].endSample) / sr;
                    if (gapSec <= 0.14) mergeAdjacentNotes(leftI);
                }
            }
        } else if (res == 71 && src) {
            pushUndo();
            for (size_t i = 0; i < src->detectedNotes.size(); ++i) {
                if (matchesTarget(i)) src->detectedNotes[i].targetMidi = src->detectedNotes[i].origMidi;
            }
            syncNotesToAudio();
            repaint();
        } else if (res == 72 && src) {
            pushUndo();
            for (size_t i = 0; i < src->detectedNotes.size(); ++i) {
                if (!matchesTarget(i)) continue;
                src->detectedNotes[i].formantShift = 0.0f;
                src->detectedNotes[i].gainDb = 0.0f;
                src->detectedNotes[i].attackPct = 100.0f;
            }
            syncNotesToAudio();
            repaint();
        } else if (res == 73 && src) {
            pushUndo();
            for (size_t i = 0; i < src->detectedNotes.size(); ++i) {
                if (!matchesTarget(i)) continue;
                src->detectedNotes[i].startSample = src->detectedNotes[i].origStartSample;
                src->detectedNotes[i].endSample = src->detectedNotes[i].origEndSample;
                src->detectedNotes[i].transitionMs = 18.0f;
                src->detectedNotes[i].transitionSmoothPct = 20.0f;
            }
            syncNotesToAudio();
            repaint();
        } else if (res == 74 && src) {
            pushUndo();
            for (size_t i = 0; i < src->detectedNotes.size(); ++i) {
                if (!matchesTarget(i)) continue;
                src->detectedNotes[i].driftPct = 100.0f;
                src->detectedNotes[i].modulationPct = 100.0f;
                src->detectedNotes[i].vibEnabled = false;
                src->detectedNotes[i].customCurve.clear();
            }
            clearDraftAndHover();
            syncNotesToAudio();
            repaint();
        } else if (res == 75 && src && !selectedNoteIndices.empty()) {
            pushUndo();
            for (auto it = selectedNoteIndices.rbegin(); it != selectedNoteIndices.rend(); ++it) {
                if (*it >= 0 && static_cast<size_t>(*it) < src->detectedNotes.size()) {
                    src->detectedNotes.erase(src->detectedNotes.begin() + *it);
                }
            }
            selectedNoteIndices.clear();
            primarySelectedIndex = -1;
            clearDraftAndHover();
            syncNotesToAudio();
            repaint();
        } else if (res == 15 && src) {
            pushUndo();
            for (auto& b : src->detectedNotes) {
                b.targetMidi = b.origMidi;
                b.startSample = b.origStartSample;
                b.endSample = b.origEndSample;
                b.driftPct = 100.0f;
                b.modulationPct = 100.0f;
                b.formantShift = 0.0f;
                b.gainDb = 0.0f;
                b.attackPct = 100.0f;
                b.transitionMs = 18.0f;
                b.transitionSmoothPct = 20.0f;
                b.vibEnabled = false;
                b.customCurve.clear();
            }
            clearDraftAndHover();
            syncNotesToAudio();
            repaint();
        } else if (res == 33) {
            darkMode = !darkMode;
            audioProcessor.editorDarkMode.store(darkMode, std::memory_order_relaxed);
            saveSettings();
            applyTheme();
        } else if (res == 36) {
            noteAuditionEnabled = !noteAuditionEnabled;
            saveSettings();
            repaint();
        } else if (res == 37) {
            showOriginalNotes = !showOriginalNotes;
            saveSettings();
            repaint();
        } else if (res == 50) {
            soloMode = !soloMode;
            if (src) src->editorSoloMode.store(soloMode, std::memory_order_relaxed);
            repaint();
        } else if (res == 51) {
            snapToScale = !snapToScale;
            audioProcessor.editorSnapToScale.store(snapToScale, std::memory_order_relaxed);
            saveSettings();
            repaint();
        } else if (res == 53) {
            openAppearancePanel();
        } else if (res == 52) {
            darkMode = false;
            snapToScale = true;
            noteAuditionEnabled = true;
            showOriginalNotes = true;
            showTrackRail = true;
            blobScale = 1.0f;
            resetAppearanceSettings();
            audioProcessor.editorDarkMode.store(false, std::memory_order_relaxed);
            audioProcessor.editorSnapToScale.store(true, std::memory_order_relaxed);
            resetShortcuts();
            saveSettings();
            applyTheme();
            resized();
            repaint();
        } else if (res == 38) {
            autoDetectKeyAndScale();
            repaint();
        } else if (res == 30) openPitchMacroPopup();
        else if (res == 34) openTimeMacroPopup();
        else if (res == 31) openLevelMacroPopup();
        else if (res == 32) openVibratoPopup();
        else if (res == 35) openShortcutsPanel();
    });
}

void ToneBlobAudioProcessorEditor::closeAllFloatingPanels() noexcept {
    pitchPanelOpen = false;
    activePitchSlider = -1;
    hoveredPitchBtn = -1;
    levelPanelOpen = false;
    activeLevelSlider = -1;
    hoveredLevelBtn = -1;
    vibPanelOpen = false;
    activeVibSlider = -1;
    hoveredVibBtn = -1;
    shortcutsPanelOpen = false;
    capturingToolIdx = -1;
    hoveredShortcutIdx = -1;
    hoveredShortcutBtn = -1;
    appearancePanelOpen = false;
    activeAppearanceSlider = -1;
    hoveredAppearanceBtn = -1;
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getShortcutsToggleRect() const noexcept {
    return { static_cast<float>(getWidth() - 204), 4.0f, 24.0f, 18.0f };
}

void ToneBlobAudioProcessorEditor::loadShortcuts() {
    juce::PropertiesFile::Options opts;
    opts.applicationName = "MeLuadyne";
    opts.filenameSuffix = ".settings";
    opts.osxLibrarySubFolder = "Application Support";
    juce::PropertiesFile pf(opts);
    const char defaults[14] = { '1', '2', '3', '4', '5', '6', 'h', 'm', '7', 'f', 'a', 'z', 'd', 's' };
    for (int i = 0; i < 14; ++i) {
        const auto s = pf.getValue("toolKey_" + juce::String(i), juce::String::charToString(defaults[i]));
        const char ch = s.isNotEmpty() ? static_cast<char>(juce::CharacterFunctions::toLowerCase(s[0])) : defaults[i];
        const bool valid = (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9');
        toolKeys[i] = valid ? ch : defaults[i];
    }
}

void ToneBlobAudioProcessorEditor::saveShortcuts() const {
    juce::PropertiesFile::Options opts;
    opts.applicationName = "MeLuadyne";
    opts.filenameSuffix = ".settings";
    opts.osxLibrarySubFolder = "Application Support";
    juce::PropertiesFile pf(opts);
    for (int i = 0; i < 14; ++i) {
        pf.setValue("toolKey_" + juce::String(i), juce::String::charToString(toolKeys[i]));
    }
    pf.saveIfNeeded();
}

void ToneBlobAudioProcessorEditor::resetShortcuts() {
    const char defaults[14] = { '1', '2', '3', '4', '5', '6', 'h', 'm', '7', 'f', 'a', 'z', 'd', 's' };
    for (int i = 0; i < 14; ++i) toolKeys[i] = defaults[i];
    saveShortcuts();
    capturingToolIdx = -1;
    repaint();
}

void ToneBlobAudioProcessorEditor::loadSettings() {
    juce::PropertiesFile::Options opts;
    opts.applicationName = "MeLuadyne";
    opts.filenameSuffix = ".settings";
    opts.osxLibrarySubFolder = "Application Support";
    juce::PropertiesFile pf(opts);
    darkMode = pf.getBoolValue("darkMode", darkMode);
    audioProcessor.editorDarkMode.store(darkMode, std::memory_order_relaxed);
    snapToScale = pf.getBoolValue("snapToScale", snapToScale);
    audioProcessor.editorSnapToScale.store(snapToScale, std::memory_order_relaxed);
    noteAuditionEnabled = pf.getBoolValue("noteAuditionEnabled", true);
    showOriginalNotes = pf.getBoolValue("showOriginalNotes", true);
    showTrackRail = pf.getBoolValue("showTrackRail", true);
    const int savedTool = std::clamp(pf.getIntValue("activeTool", static_cast<int>(ToolMode::Pitch)), 0, 13);
    activeTool = static_cast<ToolMode>(savedTool);
    blobScale = std::clamp(static_cast<float>(pf.getDoubleValue("blobScale", 1.0)), 0.4f, 2.4f);
    pitchMacroCenter = std::clamp(static_cast<float>(pf.getDoubleValue("pitchMacroCenter", 85.0)), 0.0f, 100.0f);
    pitchMacroDrift = std::clamp(static_cast<float>(pf.getDoubleValue("pitchMacroDrift", 65.0)), 0.0f, 100.0f);
    lvlSoftBoostPct = std::clamp(static_cast<float>(pf.getDoubleValue("lvlSoftBoostPct", 50.0)), 0.0f, 100.0f);
    lvlLoudCutPct = std::clamp(static_cast<float>(pf.getDoubleValue("lvlLoudCutPct", 50.0)), 0.0f, 100.0f);
    lvlSibilantDb = std::clamp(static_cast<float>(pf.getDoubleValue("lvlSibilantDb", 0.0)), -12.0f, 6.0f);
    vibDepthCents = std::clamp(static_cast<float>(pf.getDoubleValue("vibDepthCents", 42.0)), 0.0f, 140.0f);
    vibOnsetPct = std::clamp(static_cast<float>(pf.getDoubleValue("vibOnsetPct", 38.0)), 0.0f, 88.0f);
    vibRateHz = std::clamp(static_cast<float>(pf.getDoubleValue("vibRateHz", 5.5)), 2.5f, 9.5f);
    vibNaturalPct = std::clamp(static_cast<float>(pf.getDoubleValue("vibNaturalPct", 72.0)), 0.0f, 100.0f);
    vibFadeInPct = std::clamp(static_cast<float>(pf.getDoubleValue("vibFadeInPct", 45.0)), 5.0f, 100.0f);
    vibTailDropCents = std::clamp(static_cast<float>(pf.getDoubleValue("vibTailDropCents", -8.0)), -60.0f, 40.0f);
    appearanceLangVi = pf.getBoolValue("appearanceLangVi", true);
    appearancePresetIdx = std::clamp(pf.getIntValue("appearancePresetIdx", 0), -1, 5);
    bgBrightness = std::clamp(static_cast<float>(pf.getDoubleValue("bgBrightness", 0.0)), -40.0f, 40.0f);
    bgContrast = std::clamp(static_cast<float>(pf.getDoubleValue("bgContrast", 100.0)), 50.0f, 160.0f);
    bgHue = std::clamp(static_cast<float>(pf.getDoubleValue("bgHue", 220.0)), 0.0f, 360.0f);
    bgTint = std::clamp(static_cast<float>(pf.getDoubleValue("bgTint", 0.0)), 0.0f, 100.0f);
    noteHue = std::clamp(static_cast<float>(pf.getDoubleValue("noteHue", 0.0)), -180.0f, 180.0f);
    noteBrightness = std::clamp(static_cast<float>(pf.getDoubleValue("noteBrightness", 100.0)), 60.0f, 140.0f);
    noteContrast = std::clamp(static_cast<float>(pf.getDoubleValue("noteContrast", 100.0)), 60.0f, 160.0f);
    noteSaturation = std::clamp(static_cast<float>(pf.getDoubleValue("noteSaturation", 100.0)), 30.0f, 160.0f);
}

void ToneBlobAudioProcessorEditor::saveSettings() const {
    juce::PropertiesFile::Options opts;
    opts.applicationName = "MeLuadyne";
    opts.filenameSuffix = ".settings";
    opts.osxLibrarySubFolder = "Application Support";
    juce::PropertiesFile pf(opts);
    pf.setValue("darkMode", darkMode);
    pf.setValue("snapToScale", snapToScale);
    pf.setValue("noteAuditionEnabled", noteAuditionEnabled);
    pf.setValue("showOriginalNotes", showOriginalNotes);
    pf.setValue("showTrackRail", showTrackRail);
    pf.setValue("activeTool", static_cast<int>(activeTool));
    pf.setValue("blobScale", static_cast<double>(blobScale));
    pf.setValue("pitchMacroCenter", static_cast<double>(pitchMacroCenter));
    pf.setValue("pitchMacroDrift", static_cast<double>(pitchMacroDrift));
    pf.setValue("lvlSoftBoostPct", static_cast<double>(lvlSoftBoostPct));
    pf.setValue("lvlLoudCutPct", static_cast<double>(lvlLoudCutPct));
    pf.setValue("lvlSibilantDb", static_cast<double>(lvlSibilantDb));
    pf.setValue("vibDepthCents", static_cast<double>(vibDepthCents));
    pf.setValue("vibOnsetPct", static_cast<double>(vibOnsetPct));
    pf.setValue("vibRateHz", static_cast<double>(vibRateHz));
    pf.setValue("vibNaturalPct", static_cast<double>(vibNaturalPct));
    pf.setValue("vibFadeInPct", static_cast<double>(vibFadeInPct));
    pf.setValue("vibTailDropCents", static_cast<double>(vibTailDropCents));
    pf.setValue("appearanceLangVi", appearanceLangVi);
    pf.setValue("appearancePresetIdx", appearancePresetIdx);
    pf.setValue("bgBrightness", static_cast<double>(bgBrightness));
    pf.setValue("bgContrast", static_cast<double>(bgContrast));
    pf.setValue("bgHue", static_cast<double>(bgHue));
    pf.setValue("bgTint", static_cast<double>(bgTint));
    pf.setValue("noteHue", static_cast<double>(noteHue));
    pf.setValue("noteBrightness", static_cast<double>(noteBrightness));
    pf.setValue("noteContrast", static_cast<double>(noteContrast));
    pf.setValue("noteSaturation", static_cast<double>(noteSaturation));
    pf.saveIfNeeded();
}

void ToneBlobAudioProcessorEditor::autoDetectKeyAndScale() {
    auto* src = getPrimaryARASource();
    if (!src || src->detectedNotes.empty()) return;
    int detKey = 0;
    toneblob::ScaleType detScale = toneblob::ScaleType::Major;
    toneblob::OfflinePitchEngine::detectKeyAndScale(src->detectedNotes, detKey, detScale);
    if (auto* kp = audioProcessor.apvts.getParameter("key")) {
        kp->setValueNotifyingHost(kp->convertTo0to1(static_cast<float>(detKey)));
    }
    if (auto* sp = audioProcessor.apvts.getParameter("scale")) {
        sp->setValueNotifyingHost(sp->convertTo0to1(static_cast<float>(static_cast<int>(detScale))));
    }
    keyBox.setSelectedId(detKey + 1, juce::dontSendNotification);
    scaleBox.setSelectedId(static_cast<int>(detScale) + 1, juce::dontSendNotification);
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getRailAutoKeyRect() const noexcept {
    const auto plot = getEditorPlotBounds();
    return { 6.0f, plot.getY() + 68.0f, kTrackRailW - 12.0f, 22.0f };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getRailAuditionRect() const noexcept {
    const auto plot = getEditorPlotBounds();
    return { 6.0f, plot.getY() + 94.0f, kTrackRailW - 12.0f, 24.0f };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getRailOriginalNotesRect() const noexcept {
    const auto plot = getEditorPlotBounds();
    return { 6.0f, plot.getY() + 122.0f, kTrackRailW - 12.0f, 24.0f };
}

int ToneBlobAudioProcessorEditor::findAdjacentSeamAt(juce::Point<float> pt,
                                                       const std::vector<toneblob::NoteBlob>& notes,
                                                       const juce::Rectangle<float>& plot, double sr,
                                                       float& outSeamX, float& outSeamYMid) const noexcept {
    if (notes.size() < 2 || !plot.contains(pt)) return -1;
    const float laneH = plot.getHeight() / std::max(1.0f, viewMaxMidi - viewMinMidi);
    const float halfH = std::max(18.0f, laneH * 1.15f);
    for (size_t i = 0; i + 1 < notes.size(); ++i) {
        const auto& a = notes[i];
        const auto& b = notes[i + 1];
        const double gapSec = static_cast<double>(b.startSample - a.endSample) / sr;
        if (gapSec > 0.12) continue;
        const float ax2 = timeToScreenX(static_cast<double>(a.endSample) / sr, plot);
        const float bx1 = timeToScreenX(static_cast<double>(b.startSample) / sr, plot);
        const float seamX = (ax2 + bx1) * 0.5f;
        const float cyA = midiToScreenY(a.targetMidi, plot);
        const float cyB = midiToScreenY(b.targetMidi, plot);
        const float minY = std::min(cyA, cyB) - halfH;
        const float maxY = std::max(cyA, cyB) + halfH;
        if (std::abs(pt.x - seamX) <= 9.0f && pt.y >= minY && pt.y <= maxY) {
            outSeamX = seamX;
            outSeamYMid = (cyA + cyB) * 0.5f;
            return static_cast<int>(i);
        }
    }
    return -1;
}

void ToneBlobAudioProcessorEditor::mergeAdjacentNotes(int leftIdx) {
    auto* src = getPrimaryARASource();
    if (!src || leftIdx < 0 || static_cast<size_t>(leftIdx + 1) >= src->detectedNotes.size()) return;
    pushUndo();
    auto& a = src->detectedNotes[static_cast<size_t>(leftIdx)];
    const auto b = src->detectedNotes[static_cast<size_t>(leftIdx + 1)];
    const double durA = std::max(0.01, static_cast<double>(std::max<int64_t>(1, a.endSample - a.startSample)));
    const double durB = std::max(0.01, static_cast<double>(std::max<int64_t>(1, b.endSample - b.startSample)));
    const double totalDur = durA + durB;
    const float oldTargetA = a.targetMidi;
    const float oldOrigA = a.origMidi;
    const float oldTargetB = b.targetMidi;
    const float oldOrigB = b.origMidi;
    const auto oldCurveA = a.customCurve;
    const auto oldCurveB = b.customCurve;

    a.startSample = std::min(a.startSample, b.startSample);
    a.endSample = std::max(a.endSample, b.endSample);
    a.origStartSample = std::min(a.origStartSample, b.origStartSample);
    a.origEndSample = std::max(a.origEndSample, b.origEndSample);
    a.targetMidi = static_cast<float>((oldTargetA * durA + oldTargetB * durB) / totalDur);
    a.origMidi = static_cast<float>((oldOrigA * durA + oldOrigB * durB) / totalDur);
    a.isSibilant = a.isSibilant && b.isSibilant;

    // Preserve & remap custom Vovious curves proportionally across both halves
    std::vector<toneblob::CurveNode> mergedCurve;
    if (oldCurveA.size() >= 2 || oldCurveB.size() >= 2) {
        for (const auto& nd : oldCurveA) {
            mergedCurve.push_back({
                std::clamp(static_cast<float>((nd.t * durA) / totalDur), 0.0f, 1.0f),
                std::clamp(nd.offset + (oldTargetA - a.targetMidi), -6.0f, 6.0f)
            });
        }
        for (const auto& nd : oldCurveB) {
            mergedCurve.push_back({
                std::clamp(static_cast<float>((durA + nd.t * durB) / totalDur), 0.0f, 1.0f),
                std::clamp(nd.offset + (oldTargetB - a.targetMidi), -6.0f, 6.0f)
            });
        }
        std::sort(mergedCurve.begin(), mergedCurve.end(), [](const auto& x, const auto& y) { return x.t < y.t; });
    }
    a.customCurve = std::move(mergedCurve);

    // Concatenate & clamp peaks cleanly
    std::vector<float> peaks = a.envPeaks;
    peaks.insert(peaks.end(), b.envPeaks.begin(), b.envPeaks.end());
    if (peaks.size() > 64) {
        std::vector<float> res(64);
        for (size_t k = 0; k < 64; ++k) res[k] = peaks[(k * peaks.size()) / 64];
        a.envPeaks = std::move(res);
    } else {
        a.envPeaks = std::move(peaks);
    }
    // Re-center each half's contour delta to the new weighted origMidi to prevent pitch step glitch at the seam
    std::vector<float> cont;
    cont.reserve(a.contour.size() + b.contour.size());
    for (float c : a.contour) cont.push_back(std::clamp(c + (oldOrigA - a.origMidi), -6.0f, 6.0f));
    for (float c : b.contour) cont.push_back(std::clamp(c + (oldOrigB - a.origMidi), -6.0f, 6.0f));
    if (cont.size() > 240) {
        std::vector<float> res(240);
        for (size_t k = 0; k < 240; ++k) res[k] = cont[(k * cont.size()) / 240];
        a.contour = std::move(res);
    } else {
        a.contour = std::move(cont);
    }
    src->detectedNotes.erase(src->detectedNotes.begin() + leftIdx + 1);
    draftCurveNoteIndex = -1;
    draftCurveNodes.clear();
    draftCurveBackup.clear();
    dragCurveNodeIndex = -1;
    hoveredCurveNodeIndex = -1;
    hoveredCurveInsertNote = -1;
    hoveredDraftBtn = 0;
    selectedNoteIndices.clear();
    selectedNoteIndices.insert(leftIdx);
    primarySelectedIndex = leftIdx;
    hoverMergeLeftIdx = -1;
    voviousNoteIndex = -1;
    hoveredVoviousHandle = VoviousHandle::None;
    syncNotesToAudio();
    repaint();
}

void ToneBlobAudioProcessorEditor::openShortcutsPanel() {
    const bool wasOpen = shortcutsPanelOpen;
    closeAllFloatingPanels();
    shortcutsPanelOpen = !wasOpen;
    repaint();
}

namespace {
struct VstAppearancePresetDef {
    const char* nameVi;
    const char* nameEn;
    bool dark;
    uint32_t swatchBg;
    uint32_t swatchNote;
    float bgBright, bgCont, bgHue, bgTint;
    float noteHue, noteBright, noteCont, noteSat;
};

static const VstAppearancePresetDef kAppearancePresets[6] = {
    { "C\u1ed5 \u0111i\u1ec3n (Melodyne)", "Melodyne Classic", false, 0xffe8eaee, 0xffee783d,   0.0f, 100.0f, 220.0f,  0.0f,   0.0f, 100.0f, 100.0f, 100.0f },
    { "T\u1ed1i \u1ea5m (MeL\u1eeda)",      "MeLua Dark",       true,  0xff191a1f, 0xffe84a2f,   2.0f, 108.0f,  12.0f, 16.0f,  -8.0f, 104.0f, 110.0f, 118.0f },
    { "\u0110\u00eam xanh (Vovious)",       "Vovious Midnight", true,  0xff121a2b, 0xff47b8f0,   0.0f, 115.0f, 218.0f, 48.0f, 185.0f, 102.0f, 108.0f, 112.0f },
    { "T\u01b0\u01a1ng ph\u1ea3n cao",      "High Contrast",    true,  0xff0b0c0f, 0xffffb703, -14.0f, 145.0f, 220.0f,  6.0f,  18.0f, 114.0f, 132.0f, 130.0f },
    { "H\u1ed5 ph\u00e1ch \u1ea5m",         "Warm Amber",       true,  0xff1f1813, 0xfff5a623,   6.0f, 106.0f,  28.0f, 42.0f,  26.0f, 105.0f, 108.0f, 105.0f },
    { "Bi\u1ec3n xanh s\u00e1ng",           "Ocean Light",      false, 0xffdde8ef, 0xff14b8a6,  -3.0f, 110.0f, 198.0f, 38.0f, 152.0f,  96.0f, 110.0f, 108.0f },
};

static const struct { float hue; uint32_t col; const char* nameVi; const char* nameEn; } kNoteSwatches[6] = {
    {    0.0f, 0xffee783d, "Cam",                "Orange" },
    {  -18.0f, 0xffe63946, "\u0110\u1ecf L\u1eeda", "Red" },
    {   28.0f, 0xfff5b041, "V\u00e0ng",          "Gold" },
    {  148.0f, 0xff2ec4b6, "Ng\u1ecdc",          "Teal" },
    { -158.0f, 0xff3b82f6, "D\u01b0\u01a1ng",    "Blue" },
    {  -68.0f, 0xffa855f7, "T\u00edm",           "Purple" },
};

static juce::String getHueColorName(float hueDeg, bool vi) {
    float h = std::fmod(hueDeg, 360.0f);
    if (h < 0.0f) h += 360.0f;
    if (h < 18.0f || h >= 342.0f) return juce::String::fromUTF8(vi ? "\u0110\u1ecf" : "Red");
    if (h < 45.0f)  return juce::String::fromUTF8(vi ? "Cam" : "Orange");
    if (h < 70.0f)  return juce::String::fromUTF8(vi ? "V\u00e0ng" : "Yellow");
    if (h < 150.0f) return juce::String::fromUTF8(vi ? "Xanh l\u00e1" : "Green");
    if (h < 195.0f) return juce::String::fromUTF8(vi ? "Xanh ng\u1ecdc" : "Cyan");
    if (h < 255.0f) return juce::String::fromUTF8(vi ? "Xanh d\u01b0\u01a1ng" : "Blue");
    if (h < 300.0f) return juce::String::fromUTF8(vi ? "T\u00edm" : "Purple");
    return juce::String::fromUTF8(vi ? "H\u1ed3ng" : "Pink");
}
} // namespace

juce::Colour ToneBlobAudioProcessorEditor::adjustBgColour(juce::Colour c, bool isClassic) const noexcept {
    if (std::abs(bgBrightness) < 0.5f && std::abs(bgContrast - 100.0f) < 0.5f && bgTint < 0.5f) return c;
    float r = c.getFloatRed();
    float g = c.getFloatGreen();
    float b = c.getFloatBlue();
    const float pivot = isClassic ? 0.88f : 0.11f;
    const float cf = bgContrast / 100.0f;
    r = pivot + (r - pivot) * cf;
    g = pivot + (g - pivot) * cf;
    b = pivot + (b - pivot) * cf;
    const float bo = bgBrightness / 100.0f;
    r = std::clamp(r + bo, 0.0f, 1.0f);
    g = std::clamp(g + bo, 0.0f, 1.0f);
    b = std::clamp(b + bo, 0.0f, 1.0f);
    if (bgTint > 0.5f) {
        const float lum = std::clamp(0.2126f * r + 0.7152f * g + 0.0722f * b, 0.0f, 1.0f);
        const float hNorm = std::fmod(bgHue / 360.0f + 1.0f, 1.0f);
        const juce::Colour tintCol = juce::Colour::fromHSL(hNorm, isClassic ? 0.36f : 0.42f, lum, 1.0f);
        const float mix = std::clamp(bgTint / 100.0f, 0.0f, 1.0f) * 0.65f;
        r = r * (1.0f - mix) + tintCol.getFloatRed() * mix;
        g = g * (1.0f - mix) + tintCol.getFloatGreen() * mix;
        b = b * (1.0f - mix) + tintCol.getFloatBlue() * mix;
    }
    return juce::Colour::fromFloatRGBA(std::clamp(r, 0.0f, 1.0f), std::clamp(g, 0.0f, 1.0f), std::clamp(b, 0.0f, 1.0f), c.getFloatAlpha());
}

float ToneBlobAudioProcessorEditor::adjustGridAlpha(float baseAlpha) const noexcept {
    const float cf = bgContrast / 100.0f;
    return std::clamp(baseAlpha * (0.45f + 0.55f * cf), 0.0f, 1.0f);
}

juce::Colour ToneBlobAudioProcessorEditor::adjustNoteColour(juce::Colour c) const noexcept {
    if (std::abs(noteHue) < 0.5f && std::abs(noteBrightness - 100.0f) < 0.5f
        && std::abs(noteContrast - 100.0f) < 0.5f && std::abs(noteSaturation - 100.0f) < 0.5f) {
        return c;
    }
    float h = 0.0f, s = 0.0f, l = 0.0f;
    c.getHSL(h, s, l);
    h = std::fmod(h + noteHue / 360.0f + 2.0f, 1.0f);
    s = std::clamp(s * (noteSaturation / 100.0f), 0.0f, 1.0f);
    l = std::clamp(l * (noteBrightness / 100.0f), 0.0f, 1.0f);
    const juce::Colour shifted = juce::Colour::fromHSL(h, s, l, c.getFloatAlpha());
    const float cf = noteContrast / 100.0f;
    const float r = std::clamp(0.5f + (shifted.getFloatRed() - 0.5f) * cf, 0.0f, 1.0f);
    const float g = std::clamp(0.5f + (shifted.getFloatGreen() - 0.5f) * cf, 0.0f, 1.0f);
    const float b = std::clamp(0.5f + (shifted.getFloatBlue() - 0.5f) * cf, 0.0f, 1.0f);
    return juce::Colour::fromFloatRGBA(r, g, b, c.getFloatAlpha());
}

void ToneBlobAudioProcessorEditor::openAppearancePanel() {
    const bool wasOpen = appearancePanelOpen;
    closeAllFloatingPanels();
    appearancePanelOpen = !wasOpen;
    repaint();
}

void ToneBlobAudioProcessorEditor::applyAppearancePreset(int presetIdx) {
    if (presetIdx < 0 || presetIdx >= 6) return;
    const auto& p = kAppearancePresets[presetIdx];
    appearancePresetIdx = presetIdx;
    darkMode = p.dark;
    audioProcessor.editorDarkMode.store(darkMode, std::memory_order_relaxed);
    bgBrightness = p.bgBright;
    bgContrast = p.bgCont;
    bgHue = p.bgHue;
    bgTint = p.bgTint;
    noteHue = p.noteHue;
    noteBrightness = p.noteBright;
    noteContrast = p.noteCont;
    noteSaturation = p.noteSat;
    saveSettings();
    applyTheme();
    repaint();
}

void ToneBlobAudioProcessorEditor::resetAppearanceSettings() {
    applyAppearancePreset(0);
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getAppearancePanelBounds() const noexcept {
    const float pw = 336.0f;
    const float ph = 532.0f;
    const float px = std::max(10.0f, static_cast<float>(getWidth()) - pw - 16.0f);
    const float py = std::max(kMenuBarH + kToolbarH + 8.0f, (static_cast<float>(getHeight()) - ph) * 0.5f);
    return { px, std::min(py, std::max(kMenuBarH + kToolbarH + 4.0f, static_cast<float>(getHeight()) - ph - 8.0f)), pw, std::min(ph, static_cast<float>(getHeight()) - kMenuBarH - kToolbarH - 12.0f) };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getAppearancePresetRect(int index) const noexcept {
    const auto p = getAppearancePanelBounds();
    const int col = index % 2;
    const int row = index / 2;
    const float bw = (p.getWidth() - 38.0f) * 0.5f;
    return { p.getX() + 14.0f + col * (bw + 10.0f), p.getY() + 56.0f + row * 28.0f, bw, 23.0f };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getAppearanceSwatchRect(int index) const noexcept {
    const auto p = getAppearancePanelBounds();
    const float step = (p.getWidth() - 28.0f) / 6.0f;
    const float cx = p.getX() + 14.0f + step * (static_cast<float>(index) + 0.5f);
    return { cx - 11.0f, p.getY() + 318.0f, 22.0f, 22.0f };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getAppearanceSliderRect(int index) const noexcept {
    const auto p = getAppearancePanelBounds();
    const float x = p.getX() + 14.0f;
    const float w = p.getWidth() - 28.0f;
    if (index < 4) {
        return { x, p.getY() + 178.0f + index * 32.0f, w, 14.0f };
    }
    return { x, p.getY() + 382.0f + (index - 4) * 32.0f, w, 14.0f };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getAppearanceLangBtnRect() const noexcept {
    const auto p = getAppearancePanelBounds();
    return { p.getRight() - 48.0f, p.getY() + 10.0f, 34.0f, 20.0f };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getAppearanceFooterBtnRect(int index) const noexcept {
    const auto p = getAppearancePanelBounds();
    const float by = p.getBottom() - 34.0f;
    if (index == 0) return { p.getX() + 14.0f, by, 86.0f, 24.0f };
    return { p.getRight() - 88.0f, by, 74.0f, 24.0f };
}

void ToneBlobAudioProcessorEditor::paintAppearancePanel(juce::Graphics& g) const {
    const bool vi = appearanceLangVi;
    const auto p = getAppearancePanelBounds();
    g.setColour(juce::Colour(0x7a000000));
    g.fillRoundedRectangle(p.translated(0.0f, 6.0f), 8.0f);
    g.setColour(juce::Colour(0xf7191c22));
    g.fillRoundedRectangle(p, 7.0f);
    g.setColour(juce::Colour(0xff353944));
    g.drawRoundedRectangle(p, 7.0f, 1.0f);

    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(12.5f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8(vi ? "M\u00e0u s\u1eafc, S\u00e1ng t\u1ed1i & T\u01b0\u01a1ng ph\u1ea3n" : "Appearance & Colors"),
               static_cast<int>(p.getX() + 14.0f), static_cast<int>(p.getY() + 10.0f), 255, 20, juce::Justification::centredLeft);

    const auto lb = getAppearanceLangBtnRect();
    g.setColour(hoveredAppearanceBtn == 22 ? juce::Colour(0xff313744) : juce::Colour(0xff22262f));
    g.fillRoundedRectangle(lb, 4.0f);
    g.setColour(juce::Colour(0xff424957));
    g.drawRoundedRectangle(lb, 4.0f, 0.9f);
    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText(vi ? "VI" : "EN", lb.toNearestInt(), juce::Justification::centred);

    g.setColour(juce::Colour(0xff8890a0));
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8(vi ? "M\u1eaaU M\u00c0U C\u00d3 S\u1eb4N" : "PRESETS"),
               static_cast<int>(p.getX() + 14.0f), static_cast<int>(p.getY() + 38.0f), 180, 14, juce::Justification::centredLeft);

    for (int i = 0; i < 6; ++i) {
        const auto r = getAppearancePresetRect(i);
        const bool active = (appearancePresetIdx == i);
        const bool hov = (hoveredAppearanceBtn == i);
        g.setColour(active ? juce::Colour(0x28e67e32) : (hov ? juce::Colour(0xff292e39) : juce::Colour(0xff20242c)));
        g.fillRoundedRectangle(r, 4.0f);
        g.setColour(active ? juce::Colour(0xffe67e32) : juce::Colour(0xff343a47));
        g.drawRoundedRectangle(r, 4.0f, active ? 1.2f : 0.8f);
        const juce::Rectangle<float> sw(r.getX() + 5.0f, r.getY() + 4.0f, 15.0f, 15.0f);
        g.setColour(juce::Colour(kAppearancePresets[i].swatchBg));
        g.fillRoundedRectangle(sw, 2.5f);
        g.setColour(juce::Colour(kAppearancePresets[i].swatchNote));
        g.fillRoundedRectangle(sw.reduced(4.0f, 4.5f), 1.5f);
        g.setColour(juce::Colour(0xffe4e7ee));
        g.setFont(juce::Font(10.5f, active ? juce::Font::bold : juce::Font::plain));
        g.drawText(juce::String::fromUTF8(vi ? kAppearancePresets[i].nameVi : kAppearancePresets[i].nameEn),
                   static_cast<int>(sw.getRight() + 5.0f), static_cast<int>(r.getY()),
                   static_cast<int>(r.getWidth() - 28.0f), static_cast<int>(r.getHeight()), juce::Justification::centredLeft);
    }

    g.setColour(juce::Colour(0xff8890a0));
    g.setFont(juce::Font(10.0f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8(vi ? "N\u1ec0N L\u00c0M VI\u1ec6C" : "BACKGROUND"),
               static_cast<int>(p.getX() + 14.0f), static_cast<int>(p.getY() + 146.0f), 160, 14, juce::Justification::centredLeft);
    g.drawText(juce::String::fromUTF8(vi ? "M\u00c0U S\u1eaeC N\u1ed0T" : "NOTES"),
               static_cast<int>(p.getX() + 14.0f), static_cast<int>(p.getY() + 300.0f), 160, 14, juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xffa7afbe));
    g.setFont(juce::Font(10.0f, juce::Font::plain));
    g.drawText(getHueColorName(20.0f + noteHue, vi),
               static_cast<int>(p.getRight() - 120.0f), static_cast<int>(p.getY() + 300.0f), 106, 14, juce::Justification::centredRight);

    for (int i = 0; i < 6; ++i) {
        const auto sr = getAppearanceSwatchRect(i);
        const bool sel = std::abs(noteHue - kNoteSwatches[i].hue) <= 4.0f;
        g.setColour(juce::Colour(kNoteSwatches[i].col));
        g.fillEllipse(sr);
        g.setColour(sel ? juce::Colours::white : juce::Colour(0x55000000));
        g.drawEllipse(sr, sel ? 1.8f : 1.0f);
        g.setColour(sel ? juce::Colour(0xffe67e32) : juce::Colour(0xff9aa2b1));
        g.setFont(juce::Font(9.2f, sel ? juce::Font::bold : juce::Font::plain));
        g.drawText(juce::String::fromUTF8(vi ? kNoteSwatches[i].nameVi : kNoteSwatches[i].nameEn),
                   static_cast<int>(sr.getX() - 14.0f), static_cast<int>(sr.getBottom() + 2.0f),
                   static_cast<int>(sr.getWidth() + 28.0f), 13, juce::Justification::centred);
    }

    const char* labelsVi[8] = {
        "\u0110\u1ed9 s\u00e1ng n\u1ec1n",
        "\u0110\u1ed9 t\u01b0\u01a1ng ph\u1ea3n n\u1ec1n",
        "M\u00e0u \u00e1m n\u1ec1n",
        "M\u1ee9c \u00e1m m\u00e0u n\u1ec1n",
        "T\u00f4ng m\u00e0u n\u1ed1t",
        "\u0110\u1ed9 s\u00e1ng n\u1ed1t",
        "\u0110\u1ed9 t\u01b0\u01a1ng ph\u1ea3n n\u1ed1t",
        "\u0110\u1ed9 r\u1ef1c m\u00e0u n\u1ed1t"
    };
    const char* labelsEn[8] = {
        "BG Brightness", "BG Contrast", "BG Hue Tint", "BG Tint Strength",
        "Note Hue Shift", "Note Brightness", "Note Contrast", "Note Saturation"
    };
    const float vals[8] = { bgBrightness, bgContrast, bgHue, bgTint, noteHue, noteBrightness, noteContrast, noteSaturation };
    const float mins[8] = { -40.0f, 50.0f, 0.0f, 0.0f, -180.0f, 60.0f, 60.0f, 30.0f };
    const float maxs[8] = { 40.0f, 160.0f, 360.0f, 100.0f, 180.0f, 140.0f, 160.0f, 160.0f };
    const char* units[8] = { "%", "%", "\u00b0", "%", "\u00b0", "%", "%", "%" };

    for (int i = 0; i < 8; ++i) {
        const auto r = getAppearanceSliderRect(i);
        g.setColour(juce::Colour(0xffb8becb));
        g.setFont(juce::Font(10.8f, juce::Font::plain));
        g.drawText(juce::String::fromUTF8(vi ? labelsVi[i] : labelsEn[i]),
                   static_cast<int>(r.getX()), static_cast<int>(r.getY() - 16.0f), 170, 15, juce::Justification::centredLeft);
        const int rv = static_cast<int>(std::round(vals[i]));
        juce::String vt = ((i == 0 || i == 4) && rv > 0 ? "+" : "") + juce::String(rv) + juce::String::fromUTF8(units[i]);
        if (i == 2) vt += juce::String::fromUTF8(" \u00b7 ") + getHueColorName(bgHue, vi);
        else if (i == 4) vt += juce::String::fromUTF8(" \u00b7 ") + getHueColorName(20.0f + noteHue, vi);
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(10.6f, juce::Font::bold));
        g.drawText(vt, static_cast<int>(r.getRight() - 128.0f), static_cast<int>(r.getY() - 16.0f), 128, 15, juce::Justification::centredRight);
        const float cy = r.getCentreY();
        const float tx1 = r.getX() + 5.0f;
        const float tx2 = r.getRight() - 5.0f;
        const float frac = std::clamp((vals[i] - mins[i]) / (maxs[i] - mins[i]), 0.0f, 1.0f);
        g.setColour(juce::Colour(0xff3c414d));
        g.fillRoundedRectangle(tx1, cy - 2.0f, tx2 - tx1, 4.0f, 2.0f);
        g.setColour(juce::Colour(0xffe67e32));
        g.fillRoundedRectangle(tx1, cy - 2.0f, frac * (tx2 - tx1), 4.0f, 2.0f);
        const float thumbX = tx1 + frac * (tx2 - tx1);
        g.setColour(activeAppearanceSlider == i ? juce::Colour(0xffff9a47) : juce::Colour(0xffe67e32));
        g.fillEllipse(thumbX - 5.5f, cy - 5.5f, 11.0f, 11.0f);
        g.setColour(juce::Colour(0xff191c22));
        g.drawEllipse(thumbX - 5.5f, cy - 5.5f, 11.0f, 11.0f, 1.0f);
    }

    const auto bReset = getAppearanceFooterBtnRect(0);
    g.setColour(hoveredAppearanceBtn == 20 ? juce::Colour(0xff2c303a) : juce::Colour(0xff20242c));
    g.fillRoundedRectangle(bReset, 4.0f);
    g.setColour(juce::Colour(0xffcfd4de));
    g.setFont(juce::Font(11.5f, juce::Font::plain));
    g.drawText(juce::String::fromUTF8(vi ? "M\u1eb7c \u0111\u1ecbnh" : "Reset"), bReset.toNearestInt(), juce::Justification::centred);

    const auto bClose = getAppearanceFooterBtnRect(1);
    g.setColour(hoveredAppearanceBtn == 21 ? juce::Colour(0xfff28c3f) : juce::Colour(0xffe67e32));
    g.fillRoundedRectangle(bClose, 4.0f);
    g.setColour(juce::Colour(0xff14161c));
    g.setFont(juce::Font(11.5f, juce::Font::bold));
    g.drawText(vi ? "Xong" : "Done", bClose.toNearestInt(), juce::Justification::centred);
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getPitchPanelBounds() const noexcept {
    constexpr float kW = 296.0f;
    constexpr float kH = 224.0f;
    const auto anchor = getMacroBtnRect(0);
    const float px = std::clamp(anchor.getRight() - kW, 8.0f, std::max(8.0f, static_cast<float>(getWidth()) - kW - 8.0f));
    const float py = std::clamp(kMenuBarH + kToolbarH + 6.0f, 8.0f, std::max(8.0f, static_cast<float>(getHeight()) - kH - 8.0f));
    return { px, py, kW, kH };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getPitchSliderRect(int index) const noexcept {
    const auto p = getPitchPanelBounds();
    const float lx = p.getX() + 16.0f;
    const float fw = p.getWidth() - 32.0f;
    return { lx, p.getY() + 68.0f + static_cast<float>(index) * 52.0f, fw, 18.0f };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getPitchFooterBtnRect(int index) const noexcept {
    const auto p = getPitchPanelBounds();
    const float by = p.getBottom() - 46.0f;
    if (index == 0) return { p.getRight() - 150.0f, by, 58.0f, 32.0f }; // Đóng
    return { p.getRight() - 86.0f, by, 70.0f, 32.0f }; // Áp dụng
}

void ToneBlobAudioProcessorEditor::applyPitchMacro() {
    auto* src = getPrimaryARASource();
    if (!src || src->detectedNotes.empty()) return;
    const auto params = audioProcessor.readPitchParams();
    pushUndo();
    const float cAmt = std::clamp(pitchMacroCenter / 100.0f, 0.0f, 1.0f);
    const float targetDriftPct = std::clamp(100.0f - pitchMacroDrift, 0.0f, 100.0f);
    for (size_t i = 0; i < src->detectedNotes.size(); ++i) {
        if (!selectedNoteIndices.empty() && selectedNoteIndices.count(static_cast<int>(i)) == 0) continue;
        auto& b = src->detectedNotes[i];
        if (b.isSibilant) continue;
        const float target = snapToScale
            ? toneblob::OfflinePitchEngine::snapToScale(b.origMidi, params.keyRoot, params.scale)
            : std::round(b.origMidi);
        b.targetMidi = b.origMidi + (target - b.origMidi) * cAmt;
        b.driftPct = targetDriftPct;
    }
    syncNotesToAudio();
    repaint();
}

void ToneBlobAudioProcessorEditor::paintPitchMacroPanel(juce::Graphics& g, int selectedCount) const {
    const auto p = getPitchPanelBounds();
    g.setColour(juce::Colour(0x78000000));
    g.fillRoundedRectangle(p.translated(0.0f, 6.0f), 8.0f);
    g.setColour(juce::Colour(0xff1c1f26));
    g.fillRoundedRectangle(p, 7.0f);
    g.setColour(juce::Colour(0xff353944));
    g.drawRoundedRectangle(p, 7.0f, 1.0f);

    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.drawText("Correct Pitch Macro", static_cast<int>(p.getX() + 16.0f), static_cast<int>(p.getY() + 12.0f), 200, 22, juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xff9aa0ad));
    g.setFont(juce::Font(11.5f, juce::Font::plain));
    g.drawText(juce::String(std::max(1, selectedCount)) + juce::String::fromUTF8(" n\u1ed1t"),
               static_cast<int>(p.getRight() - 68.0f), static_cast<int>(p.getY() + 12.0f), 52, 22, juce::Justification::centredRight);

    auto drawSlider = [&](int idx, const char* label, float valPct) {
        const auto srRect = getPitchSliderRect(idx);
        g.setFont(juce::Font(11.5f, juce::Font::plain));
        g.setColour(juce::Colour(0xffb8becb));
        g.drawText(label, static_cast<int>(srRect.getX()), static_cast<int>(srRect.getY() - 21.0f), 180, 18, juce::Justification::centredLeft);
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(11.5f, juce::Font::bold));
        g.drawText(juce::String(static_cast<int>(std::round(valPct))) + "%",
                   static_cast<int>(srRect.getRight() - 60.0f), static_cast<int>(srRect.getY() - 21.0f), 60, 18, juce::Justification::centredRight);
        const float cy = srRect.getCentreY();
        const float tx1 = srRect.getX() + 5.0f;
        const float tx2 = srRect.getRight() - 5.0f;
        g.setColour(juce::Colour(0xff3c414d));
        g.fillRoundedRectangle(tx1, cy - 2.0f, tx2 - tx1, 4.0f, 2.0f);
        const float thumbX = tx1 + std::clamp(valPct / 100.0f, 0.0f, 1.0f) * (tx2 - tx1);
        g.setColour(activePitchSlider == idx ? juce::Colour(0xffff9a47) : juce::Colour(0xffe67e32));
        g.fillEllipse(thumbX - 6.0f, cy - 6.0f, 12.0f, 12.0f);
        g.setColour(juce::Colour(0xff1c1f26));
        g.drawEllipse(thumbX - 6.0f, cy - 6.0f, 12.0f, 12.0f, 1.0f);
    };
    drawSlider(0, "Pitch Center", pitchMacroCenter);
    drawSlider(1, "Pitch Drift", pitchMacroDrift);

    const auto bClose = getPitchFooterBtnRect(0);
    if (hoveredPitchBtn == 0) {
        g.setColour(juce::Colour(0xff2c303a));
        g.fillRoundedRectangle(bClose, 4.0f);
    }
    g.setColour(juce::Colour(0xffb8becb));
    g.setFont(juce::Font(12.0f, juce::Font::plain));
    g.drawText(juce::String::fromUTF8("\u0110\u00f3ng"), bClose.toNearestInt(), juce::Justification::centred);

    const auto bApply = getPitchFooterBtnRect(1);
    g.setColour(hoveredPitchBtn == 1 ? juce::Colour(0xfff28c3f) : juce::Colour(0xffe67e32));
    g.fillRoundedRectangle(bApply, 4.0f);
    g.setColour(juce::Colour(0xff14161c));
    g.setFont(juce::Font(12.0f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8("\u00c1p d\u1ee5ng"), bApply.toNearestInt(), juce::Justification::centred);
}

void ToneBlobAudioProcessorEditor::openPitchMacroPopup() {
    const bool wasOpen = pitchPanelOpen;
    closeAllFloatingPanels();
    pitchPanelOpen = !wasOpen;
    repaint();
}

void ToneBlobAudioProcessorEditor::openTimeMacroPopup() {
    closeAllFloatingPanels();
    juce::PopupMenu m;
    m.addSectionHeader("Quantize Time Macro (1/8 Grid)");
    m.addItem(1, "Intensity 50% (Natural)");
    m.addItem(2, "Intensity 75% (Tight)");
    m.addItem(3, "Intensity 100% (Snap to Grid)");
    m.addSeparator();
    m.addItem(4, "Reset Timing to Original");
    const auto r = getMacroBtnRect(1).toNearestInt();
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(localAreaToGlobal(r)), [this](int res) {
        auto* src = getPrimaryARASource();
        if (!src || res == 0) return;
        const double sr = std::max(8000.0, src->getSampleRate());
        const double stepSec = (60.0 / std::max(40.0, hostBpm)) * 0.5; // 1/8 note
        pushUndo();
        for (size_t i = 0; i < src->detectedNotes.size(); ++i) {
            if (!selectedNoteIndices.empty() && selectedNoteIndices.count(static_cast<int>(i)) == 0) continue;
            auto& b = src->detectedNotes[i];
            if (res == 4) {
                b.startSample = b.origStartSample;
                b.endSample = b.origEndSample;
            } else {
                const float amt = res == 1 ? 0.5f : res == 2 ? 0.75f : 1.0f;
                const double startSec = static_cast<double>(b.startSample) / sr;
                const double snapped = std::round(startSec / stepSec) * stepSec;
                const int64_t delta = static_cast<int64_t>((snapped - startSec) * amt * sr);
                const int64_t dur = std::max<int64_t>(256, b.endSample - b.startSample);
                b.startSample = std::max<int64_t>(0, b.startSample + delta);
                b.endSample = b.startSample + dur;
            }
        }
        syncNotesToAudio();
        repaint();
    });
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getLevelPanelBounds() const noexcept {
    constexpr float kW = 318.0f;
    constexpr float kH = 284.0f;
    const auto anchor = getMacroBtnRect(2);
    const float px = std::clamp(anchor.getRight() - kW, 8.0f, std::max(8.0f, static_cast<float>(getWidth()) - kW - 8.0f));
    const float py = std::clamp(kMenuBarH + kToolbarH + 6.0f, 8.0f, std::max(8.0f, static_cast<float>(getHeight()) - kH - 8.0f));
    return { px, py, kW, kH };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getLevelSliderRect(int index) const noexcept {
    const auto p = getLevelPanelBounds();
    const float lx = p.getX() + 16.0f;
    const float fw = p.getWidth() - 32.0f;
    if (index == 0) return { lx, p.getY() + 68.0f, fw, 18.0f };
    if (index == 1) return { lx, p.getY() + 120.0f, fw, 18.0f };
    return { lx, p.getY() + 186.0f, fw, 18.0f };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getLevelFooterBtnRect(int index) const noexcept {
    const auto p = getLevelPanelBounds();
    const float by = p.getBottom() - 46.0f;
    if (index == 0) return { p.getRight() - 150.0f, by, 58.0f, 32.0f }; // Đóng
    return { p.getRight() - 86.0f, by, 70.0f, 32.0f }; // Áp dụng
}

void ToneBlobAudioProcessorEditor::applyLevelMacro() {
    auto* src = getPrimaryARASource();
    if (!src || src->detectedNotes.empty()) return;
    pushUndo();
    float avgAmp = 0.0f;
    int cnt = 0;
    for (const auto& b : src->detectedNotes) {
        if (b.isSibilant || b.envPeaks.empty()) continue;
        float s = 0.0f; for (float pk : b.envPeaks) s += pk;
        avgAmp += s / static_cast<float>(b.envPeaks.size()); cnt++;
    }
    avgAmp = cnt > 0 ? std::max(0.05f, avgAmp / static_cast<float>(cnt)) : 0.5f;
    const float qAmt = std::clamp(lvlSoftBoostPct / 100.0f, 0.0f, 1.0f);
    const float lAmt = std::clamp(lvlLoudCutPct / 100.0f, 0.0f, 1.0f);
    for (size_t i = 0; i < src->detectedNotes.size(); ++i) {
        if (!selectedNoteIndices.empty() && selectedNoteIndices.count(static_cast<int>(i)) == 0) continue;
        auto& b = src->detectedNotes[i];
        if (b.isSibilant) {
            b.gainDb = std::clamp(lvlSibilantDb, -18.0f, 12.0f);
            continue;
        }
        float noteAmp = avgAmp;
        if (!b.envPeaks.empty()) {
            float s = 0.0f; for (float pk : b.envPeaks) s += pk;
            noteAmp = std::max(0.05f, s / static_cast<float>(b.envPeaks.size()));
        }
        const float diffDb = 20.0f * std::log10(avgAmp / noteAmp);
        const float amt = diffDb > 0.0f ? qAmt : lAmt;
        b.gainDb = std::clamp(diffDb * amt, -14.0f, 12.0f);
    }
    syncNotesToAudio();
    repaint();
}

void ToneBlobAudioProcessorEditor::paintLevelMacroPanel(juce::Graphics& g, int selectedCount) const {
    const auto p = getLevelPanelBounds();
    g.setColour(juce::Colour(0x78000000));
    g.fillRoundedRectangle(p.translated(0.0f, 6.0f), 8.0f);
    g.setColour(juce::Colour(0xff1c1f26));
    g.fillRoundedRectangle(p, 7.0f);
    g.setColour(juce::Colour(0xff353944));
    g.drawRoundedRectangle(p, 7.0f, 1.0f);

    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(12.5f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8("Leveling Macro (C\u00e2n \u0111\u1ec1u \u00e2m l\u01b0\u1ee3ng)"),
               static_cast<int>(p.getX() + 16.0f), static_cast<int>(p.getY() + 12.0f), 232, 22, juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xff9aa0ad));
    g.setFont(juce::Font(11.5f, juce::Font::plain));
    g.drawText(juce::String(std::max(1, selectedCount)) + juce::String::fromUTF8(" n\u1ed1t"),
               static_cast<int>(p.getRight() - 62.0f), static_cast<int>(p.getY() + 12.0f), 46, 22, juce::Justification::centredRight);

    auto drawSlider = [&](int idx, const char* labelUtf8, const juce::String& valStr, juce::Colour valCol, float normVal) {
        const auto srRect = getLevelSliderRect(idx);
        g.setFont(juce::Font(11.5f, juce::Font::plain));
        g.setColour(juce::Colour(0xffb8becb));
        g.drawText(juce::String::fromUTF8(labelUtf8),
                   static_cast<int>(srRect.getX()), static_cast<int>(srRect.getY() - 21.0f), 210, 18, juce::Justification::centredLeft);
        g.setColour(valCol);
        g.setFont(juce::Font(11.5f, juce::Font::bold));
        g.drawText(valStr,
                   static_cast<int>(srRect.getRight() - 64.0f), static_cast<int>(srRect.getY() - 21.0f), 64, 18, juce::Justification::centredRight);
        const float cy = srRect.getCentreY();
        const float tx1 = srRect.getX() + 5.0f;
        const float tx2 = srRect.getRight() - 5.0f;
        g.setColour(juce::Colour(0xff3c414d));
        g.fillRoundedRectangle(tx1, cy - 2.0f, tx2 - tx1, 4.0f, 2.0f);
        const float thumbX = tx1 + std::clamp(normVal, 0.0f, 1.0f) * (tx2 - tx1);
        g.setColour(activeLevelSlider == idx ? juce::Colour(0xffff9a47) : juce::Colour(0xffe67e32));
        g.fillEllipse(thumbX - 6.0f, cy - 6.0f, 12.0f, 12.0f);
        g.setColour(juce::Colour(0xff1c1f26));
        g.drawEllipse(thumbX - 6.0f, cy - 6.0f, 12.0f, 12.0f, 1.0f);
    };

    drawSlider(0, "N\u00e2ng n\u1ed1t nh\u1ecf l\u1edbn l\u00ean",
               juce::String(static_cast<int>(std::round(lvlSoftBoostPct))) + "%",
               juce::Colour(0xff4ade80), lvlSoftBoostPct / 100.0f);
    drawSlider(1, "H\u1ea1 n\u1ed1t l\u1edbn nh\u1ecf l\u1ea1i",
               juce::String(static_cast<int>(std::round(lvlLoudCutPct))) + "%",
               juce::Colour(0xfffb923c), lvlLoudCutPct / 100.0f);

    // Subtle divider above Sibilant slider (matches screenshot)
    g.setColour(juce::Colour(0xff2e323d));
    g.drawHorizontalLine(static_cast<int>(p.getY() + 150.0f), p.getX() + 16.0f, p.getRight() - 16.0f);

    const int sibInt = static_cast<int>(std::round(lvlSibilantDb));
    drawSlider(2, "\u00c2m gi\u00f3 (Sibilant)",
               (sibInt > 0 ? "+" : "") + juce::String(sibInt) + " dB",
               juce::Colours::white, (lvlSibilantDb + 18.0f) / 30.0f);

    const auto bClose = getLevelFooterBtnRect(0);
    if (hoveredLevelBtn == 0) {
        g.setColour(juce::Colour(0xff2c303a));
        g.fillRoundedRectangle(bClose, 4.0f);
    }
    g.setColour(juce::Colour(0xffb8becb));
    g.setFont(juce::Font(12.0f, juce::Font::plain));
    g.drawText(juce::String::fromUTF8("\u0110\u00f3ng"), bClose.toNearestInt(), juce::Justification::centred);

    const auto bApply = getLevelFooterBtnRect(1);
    g.setColour(hoveredLevelBtn == 1 ? juce::Colour(0xfff28c3f) : juce::Colour(0xffe67e32));
    g.fillRoundedRectangle(bApply, 4.0f);
    g.setColour(juce::Colour(0xff14161c));
    g.setFont(juce::Font(12.0f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8("\u00c1p d\u1ee5ng"), bApply.toNearestInt(), juce::Justification::centred);
}

void ToneBlobAudioProcessorEditor::openLevelMacroPopup() {
    const bool wasOpen = levelPanelOpen;
    closeAllFloatingPanels();
    levelPanelOpen = !wasOpen;
    repaint();
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getShortcutsPanelBounds() const noexcept {
    constexpr float kW = 424.0f;
    constexpr float kH = 344.0f;
    const float px = std::clamp((static_cast<float>(getWidth()) - kW) * 0.5f, 8.0f, std::max(8.0f, static_cast<float>(getWidth()) - kW - 8.0f));
    const float py = std::clamp(kMenuBarH + kToolbarH + 10.0f, 8.0f, std::max(8.0f, static_cast<float>(getHeight()) - kH - 8.0f));
    return { px, py, kW, kH };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getShortcutRowRect(int index) const noexcept {
    const auto p = getShortcutsPanelBounds();
    const int col = index / 7;
    const int row = index % 7;
    const float colW = (p.getWidth() - 40.0f) * 0.5f;
    const float rx = p.getX() + 14.0f + static_cast<float>(col) * (colW + 12.0f);
    const float ry = p.getY() + 62.0f + static_cast<float>(row) * 31.0f;
    return { rx, ry, colW, 27.0f };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getShortcutFooterBtnRect(int index) const noexcept {
    const auto p = getShortcutsPanelBounds();
    const float by = p.getBottom() - 42.0f;
    if (index == 0) return { p.getX() + 14.0f, by, 86.0f, 28.0f }; // Mặc định
    return { p.getRight() - 80.0f, by, 66.0f, 28.0f }; // Đóng
}

void ToneBlobAudioProcessorEditor::paintShortcutsPanel(juce::Graphics& g) const {
    const auto p = getShortcutsPanelBounds();
    g.setColour(juce::Colour(0x88000000));
    g.fillRoundedRectangle(p.translated(0.0f, 6.0f), 8.0f);
    g.setColour(juce::Colour(0xff1c1f26));
    g.fillRoundedRectangle(p, 7.0f);
    g.setColour(juce::Colour(0xff353944));
    g.drawRoundedRectangle(p, 7.0f, 1.0f);

    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(13.0f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8("C\u00e0i \u0111\u1eb7t ph\u00edm t\u1eaft c\u00f4ng c\u1ee5"),
               static_cast<int>(p.getX() + 14.0f), static_cast<int>(p.getY() + 12.0f), 260, 20, juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xff9aa0ad));
    g.setFont(juce::Font(10.5f, juce::Font::plain));
    g.drawText(juce::String::fromUTF8("Nh\u1ea5n v\u00e0o \u00f4 ph\u00edm r\u1ed3i b\u1ea5m ph\u00edm m\u1edbi (A-Z, 0-9). ESC \u0111\u1ec3 h\u1ee7y."),
               static_cast<int>(p.getX() + 14.0f), static_cast<int>(p.getY() + 33.0f), static_cast<int>(p.getWidth() - 28.0f), 16, juce::Justification::centredLeft);

    const char* names[14] = {
        "Main Tool", "Pitch Tool", "Formant", "Amplitude", "Time Tool", "Note Split", "Scroll / Hand",
        "Modulation", "Brush Draw", "Fade Tool", "Attack Speed", "Zoom Tool", "Pitch Drift", "Sibilant"
    };

    for (int i = 0; i < 14; ++i) {
        const auto rr = getShortcutRowRect(i);
        const bool isCap = (capturingToolIdx == i);
        const bool isHov = (hoveredShortcutIdx == i);
        g.setColour(isCap ? juce::Colour(0xff302820) : (isHov ? juce::Colour(0xff282c36) : juce::Colour(0xff22252d)));
        g.fillRoundedRectangle(rr, 4.0f);
        g.setColour(isCap ? juce::Colour(0xffe67e32) : (isHov ? juce::Colour(0xff4c5364) : juce::Colour(0xff2f3440)));
        g.drawRoundedRectangle(rr, 4.0f, 1.0f);

        drawToolIcon(g, kAllTools[i], { rr.getX() + 6.0f, rr.getY() + 5.0f, 17.0f, 17.0f },
                     isCap ? juce::Colour(0xffe67e32) : juce::Colour(0xffcfd4de), 0.0f);
        g.setColour(juce::Colour(0xffdfe3ec));
        g.setFont(juce::Font(11.0f, juce::Font::plain));
        g.drawText(names[i], static_cast<int>(rr.getX() + 28.0f), static_cast<int>(rr.getY()),
                   static_cast<int>(rr.getWidth() - 78.0f), static_cast<int>(rr.getHeight()), juce::Justification::centredLeft);

        const juce::Rectangle<float> cap(rr.getRight() - 46.0f, rr.getY() + 4.0f, 40.0f, 19.0f);
        g.setColour(isCap ? juce::Colour(0xffe67e32) : juce::Colour(0xff15171d));
        g.fillRoundedRectangle(cap, 3.0f);
        g.setColour(isCap ? juce::Colour(0xffffb37a) : juce::Colour(0xff404655));
        g.drawRoundedRectangle(cap, 3.0f, 1.0f);
        g.setColour(isCap ? juce::Colour(0xff14161c) : juce::Colours::white);
        g.setFont(juce::Font(10.5f, juce::Font::bold));
        const juce::String kTxt = isCap ? "..." : juce::String::charToString(static_cast<juce::juce_wchar>(juce::CharacterFunctions::toUpperCase(toolKeys[i])));
        g.drawText(kTxt, cap.toNearestInt(), juce::Justification::centred);
    }

    g.setColour(juce::Colour(0xff2e323d));
    g.drawHorizontalLine(static_cast<int>(p.getBottom() - 52.0f), p.getX() + 14.0f, p.getRight() - 14.0f);

    const auto bReset = getShortcutFooterBtnRect(0);
    g.setColour(hoveredShortcutBtn == 0 ? juce::Colour(0xff383d4a) : juce::Colour(0xff282c36));
    g.fillRoundedRectangle(bReset, 4.0f);
    g.setColour(hoveredShortcutBtn == 0 ? juce::Colour(0xffe67e32) : juce::Colour(0xff4a5060));
    g.drawRoundedRectangle(bReset, 4.0f, 1.0f);
    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(11.0f, juce::Font::plain));
    g.drawText(juce::String::fromUTF8("M\u1eb7c \u0111\u1ecbnh"), bReset.toNearestInt(), juce::Justification::centred);

    const auto bClose = getShortcutFooterBtnRect(1);
    g.setColour(hoveredShortcutBtn == 1 ? juce::Colour(0xfff28c3f) : juce::Colour(0xffe67e32));
    g.fillRoundedRectangle(bClose, 4.0f);
    g.setColour(juce::Colour(0xff14161c));
    g.setFont(juce::Font(11.5f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8("\u0110\u00f3ng"), bClose.toNearestInt(), juce::Justification::centred);
}

void ToneBlobAudioProcessorEditor::openVibratoPopup() {
    if (vibPanelOpen) {
        closeAllFloatingPanels();
        repaint();
        return;
    }
    closeAllFloatingPanels();
    if (auto* src = getPrimaryARASource()) {
        int refIdx = -1;
        if (primarySelectedIndex >= 0 && static_cast<size_t>(primarySelectedIndex) < src->detectedNotes.size())
            refIdx = primarySelectedIndex;
        else if (!selectedNoteIndices.empty()) {
            const int first = *selectedNoteIndices.begin();
            if (first >= 0 && static_cast<size_t>(first) < src->detectedNotes.size()) refIdx = first;
        }
        if (refIdx >= 0) {
            const auto& b = src->detectedNotes[static_cast<size_t>(refIdx)];
            if (b.vibEnabled && b.vibDepthCents > 0.1f) {
                vibDepthCents = std::clamp(b.vibDepthCents, 0.0f, 120.0f);
                vibOnsetPct = std::clamp(b.vibOnsetPct, 0.0f, 85.0f);
                vibRateHz = std::clamp(b.vibRateHz, 2.5f, 9.0f);
                vibNaturalPct = std::clamp(b.vibNaturalPct, 0.0f, 100.0f);
                vibFadeInPct = std::clamp(b.vibFadeInPct, 10.0f, 100.0f);
                vibTailDropCents = std::clamp(b.vibTailDropCents, -45.0f, 45.0f);
            }
        }
    }
    vibPanelOpen = true;
    activeVibSlider = -1;
    hoveredVibBtn = -1;
    repaint();
}

std::vector<toneblob::CurveNode> ToneBlobAudioProcessorEditor::simplifyCurveToVoviousNodes(
    const std::vector<toneblob::CurveNode>& raw) {
    if (raw.empty()) return {};
    std::vector<toneblob::CurveNode> sorted;
    sorted.reserve(raw.size());
    for (const auto& pt : raw) {
        sorted.push_back({ std::clamp(pt.t, 0.0f, 1.0f), std::clamp(pt.offset, -6.0f, 6.0f) });
    }
    if (sorted.size() <= 2) {
        std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
        return sorted;
    }
    std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
    std::vector<toneblob::CurveNode> dedup;
    dedup.push_back(sorted.front());
    for (size_t i = 1; i < sorted.size(); ++i) {
        if (sorted[i].t - dedup.back().t >= 0.012f) {
            dedup.push_back(sorted[i]);
        }
    }
    if (dedup.size() <= 3) return dedup;

    // 3-tap denoise so hand jitter never spawns cluttered overlapping dots
    std::vector<toneblob::CurveNode> smooth(dedup.size());
    for (size_t i = 0; i < dedup.size(); ++i) {
        if (i == 0 || i + 1 == dedup.size()) {
            smooth[i] = dedup[i];
        } else {
            const float off = 0.22f * dedup[i - 1].offset + 0.56f * dedup[i].offset + 0.22f * dedup[i + 1].offset;
            smooth[i] = { dedup[i].t, std::clamp(off, -6.0f, 6.0f) };
        }
    }

    // Ramer-Douglas-Peucker in perceptual (t, offset * 0.35) space -> clean peak/valley nodes
    const float yScale = 0.35f;
    std::vector<bool> keep(smooth.size(), false);
    keep.front() = true;
    keep.back() = true;

    std::function<void(size_t, size_t, float)> rdp = [&](size_t lo, size_t hi, float eps) {
        if (hi <= lo + 1) return;
        const float ax = smooth[lo].t;
        const float ay = smooth[lo].offset * yScale;
        const float bx = smooth[hi].t;
        const float by = smooth[hi].offset * yScale;
        const float dx = bx - ax;
        const float dy = by - ay;
        const float lenSq = dx * dx + dy * dy;
        float bestDist = -1.0f;
        size_t bestIdx = lo;
        for (size_t i = lo + 1; i < hi; ++i) {
            const float px = smooth[i].t;
            const float py = smooth[i].offset * yScale;
            float dist = 0.0f;
            if (lenSq < 1e-9f) {
                dist = std::hypot(px - ax, py - ay);
            } else {
                const float proj = std::clamp(((px - ax) * dx + (py - ay) * dy) / lenSq, 0.0f, 1.0f);
                dist = std::hypot(px - (ax + proj * dx), py - (ay + proj * dy));
            }
            if (dist > bestDist) {
                bestDist = dist;
                bestIdx = i;
            }
        }
        if (bestDist > eps && bestIdx > lo && bestIdx < hi) {
            keep[bestIdx] = true;
            rdp(lo, bestIdx, eps);
            rdp(bestIdx, hi, eps);
        }
    };

    rdp(0, smooth.size() - 1, 0.036f);

    // Preserve salient local extrema (peaks & valleys) for accurate Vovious curve control
    for (size_t i = 1; i + 1 < smooth.size(); ++i) {
        const float prev = smooth[i - 1].offset;
        const float curr = smooth[i].offset;
        const float next = smooth[i + 1].offset;
        const bool isPeak = (curr > prev && curr >= next);
        const bool isValley = (curr < prev && curr <= next);
        if (isPeak || isValley) {
            const float prom = std::min(std::abs(curr - prev), std::abs(curr - next));
            if (prom >= 0.14f) keep[i] = true;
        }
    }

    std::vector<size_t> indices;
    for (size_t i = 0; i < smooth.size(); ++i) if (keep[i]) indices.push_back(i);

    if (indices.size() > 18) {
        std::fill(keep.begin(), keep.end(), false);
        keep.front() = true;
        keep.back() = true;
        rdp(0, smooth.size() - 1, 0.07f);
        indices.clear();
        for (size_t i = 0; i < smooth.size(); ++i) if (keep[i]) indices.push_back(i);
    }

    std::vector<toneblob::CurveNode> result;
    for (size_t k = 0; k < indices.size(); ++k) {
        const auto& pt = smooth[indices[k]];
        const bool isEnd = (k + 1 == indices.size());
        if (result.empty() || isEnd || pt.t - result.back().t >= 0.032f) {
            result.push_back({ pt.t, pt.offset });
        }
        if (result.size() >= 18) break;
    }
    return result;
}

std::vector<toneblob::CurveNode> ToneBlobAudioProcessorEditor::bakeVibratoNodes(
    const toneblob::NoteBlob& b, double sr,
    float depthCents, float onsetPct, float rateHz,
    float naturalPct, float fadeInPct, float tailDropCents) {
    toneblob::NoteBlob tmp = b;
    tmp.vibEnabled = true;
    tmp.vibDepthCents = depthCents;
    tmp.vibOnsetPct = onsetPct;
    tmp.vibRateHz = rateHz;
    tmp.vibNaturalPct = naturalPct;
    tmp.vibFadeInPct = fadeInPct;
    tmp.vibTailDropCents = tailDropCents;

    const float onset = std::clamp(onsetPct / 100.0f, 0.0f, 0.90f);
    std::vector<toneblob::CurveNode> raw;
    raw.push_back({ 0.0f, 0.0f });
    if (onset > 0.14f) raw.push_back({ onset * 0.5f, 0.0f });
    raw.push_back({ onset, 0.0f });

    constexpr int kSamples = 72;
    for (int i = 1; i <= kSamples; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(kSamples);
        const float tNorm = std::clamp(onset + (1.0f - onset) * u, 0.0f, 1.0f);
        const float off = std::clamp(toneblob::OfflinePitchEngine::evaluateTailVibrato(tmp, tNorm, sr), -6.0f, 6.0f);
        raw.push_back({ tNorm, off });
    }
    return simplifyCurveToVoviousNodes(raw);
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getDraftBarBounds(
    const toneblob::NoteBlob& b, double sr, const juce::Rectangle<float>& plot) const noexcept {
    constexpr float kBarW = 56.0f;
    constexpr float kBarH = 28.0f;
    const float x1 = timeToScreenX(static_cast<double>(b.startSample) / sr, plot);
    const float x2 = timeToScreenX(static_cast<double>(b.endSample) / sr, plot);
    const float bw = std::max(10.0f, x2 - x1);
    float lastX = x2;
    float minY = midiToScreenY(b.targetMidi, plot);
    if (!draftCurveNodes.empty()) {
        lastX = x1 + draftCurveNodes.back().t * bw;
        for (const auto& nd : draftCurveNodes) {
            minY = std::min(minY, midiToScreenY(b.targetMidi + nd.offset, plot));
        }
    }
    const float bx = std::clamp(lastX - kBarW * 0.25f, plot.getX() + 6.0f, plot.getRight() - kBarW - 6.0f);
    const float by = std::clamp(minY - kBarH - 12.0f, plot.getY() + 6.0f, plot.getBottom() - kBarH - 6.0f);
    return { bx, by, kBarW, kBarH };
}

void ToneBlobAudioProcessorEditor::commitDraftCurve() {
    if (draftCurveNoteIndex >= 0) {
        if (auto* src = getPrimaryARASource()) {
            if (static_cast<size_t>(draftCurveNoteIndex) < src->detectedNotes.size()) {
                src->detectedNotes[static_cast<size_t>(draftCurveNoteIndex)].customCurve = draftCurveNodes;
                syncNotesToAudio();
            }
        }
    }
    draftCurveNoteIndex = -1;
    draftCurveNodes.clear();
    draftCurveBackup.clear();
    dragCurveNodeIndex = -1;
    hoveredCurveNodeIndex = -1;
    hoveredCurveInsertNote = -1;
    hoveredDraftBtn = 0;
    repaint();
}

void ToneBlobAudioProcessorEditor::cancelDraftCurve() {
    if (draftCurveNoteIndex >= 0) {
        if (auto* src = getPrimaryARASource()) {
            if (static_cast<size_t>(draftCurveNoteIndex) < src->detectedNotes.size()) {
                src->detectedNotes[static_cast<size_t>(draftCurveNoteIndex)].customCurve = draftCurveBackup;
                syncNotesToAudio();
            }
        }
    }
    draftCurveNoteIndex = -1;
    draftCurveNodes.clear();
    draftCurveBackup.clear();
    dragCurveNodeIndex = -1;
    hoveredCurveNodeIndex = -1;
    hoveredCurveInsertNote = -1;
    hoveredDraftBtn = 0;
    repaint();
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getVibPanelBounds() const noexcept {
    constexpr float kW = 326.0f;
    constexpr float kH = 414.0f;
    const auto anchor = getMacroBtnRect(3);
    const float px = std::clamp(anchor.getRight() - kW, 8.0f, std::max(8.0f, static_cast<float>(getWidth()) - kW - 8.0f));
    const float py = std::clamp(kMenuBarH + kToolbarH + 6.0f, 8.0f, std::max(8.0f, static_cast<float>(getHeight()) - kH - 8.0f));
    return { px, py, kW, kH };
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getVibPresetRect(int index) const noexcept {
    const auto p = getVibPanelBounds();
    const float innerW = p.getWidth() - 28.0f;
    const float gap = 5.0f;
    const float y = p.getY() + 118.0f;
    // Slightly wider first & last buttons to fit Vietnamese labels cleanly
    const float weights[5] = { 1.15f, 0.92f, 0.72f, 0.76f, 1.25f };
    float totalW = 0.0f;
    for (float w : weights) totalW += w;
    float x = p.getX() + 14.0f;
    for (int i = 0; i < 5; ++i) {
        const float bw = (innerW - gap * 4.0f) * (weights[i] / totalW);
        if (i == index) return { x, y, bw, 25.0f };
        x += bw + gap;
    }
    return {};
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getVibSliderRect(int index) const noexcept {
    const auto p = getVibPanelBounds();
    const float lx = p.getX() + 14.0f;
    const float fullW = p.getWidth() - 28.0f;
    const float halfW = (fullW - 14.0f) * 0.5f;
    const float row0 = p.getY() + 174.0f;
    constexpr float kStep = 41.0f;
    if (index == 0) return { lx, row0 + kStep * 0.0f, fullW, 18.0f };
    if (index == 1) return { lx, row0 + kStep * 1.0f, fullW, 18.0f };
    if (index == 2) return { lx, row0 + kStep * 2.0f, fullW, 18.0f };
    if (index == 3) return { lx, row0 + kStep * 3.0f, fullW, 18.0f };
    if (index == 4) return { lx, row0 + kStep * 4.0f, halfW, 18.0f };
    if (index == 5) return { lx + halfW + 14.0f, row0 + kStep * 4.0f, halfW, 18.0f };
    return {};
}

juce::Rectangle<float> ToneBlobAudioProcessorEditor::getVibFooterBtnRect(int index) const noexcept {
    const auto p = getVibPanelBounds();
    const float y = p.getBottom() - 40.0f;
    if (index == 0) return { p.getX() + 14.0f, y, 126.0f, 28.0f };     // Vẽ line (Vovious)
    if (index == 1) return { p.getRight() - 134.0f, y, 50.0f, 28.0f };  // Đóng
    if (index == 2) return { p.getRight() - 78.0f, y, 64.0f, 28.0f };   // Áp dụng
    return {};
}

void ToneBlobAudioProcessorEditor::applyVibratoParamsToSelected(bool enabled) {
    auto* src = getPrimaryARASource();
    if (!src) return;
    pushUndo();
    for (size_t i = 0; i < src->detectedNotes.size(); ++i) {
        if (!selectedNoteIndices.empty() && selectedNoteIndices.count(static_cast<int>(i)) == 0) continue;
        auto& b = src->detectedNotes[i];
        if (b.isSibilant) continue;
        b.vibEnabled = enabled && vibDepthCents > 0.1f;
        b.vibDepthCents = b.vibEnabled ? vibDepthCents : 0.0f;
        b.vibOnsetPct = vibOnsetPct;
        b.vibRateHz = vibRateHz;
        b.vibNaturalPct = vibNaturalPct;
        b.vibFadeInPct = vibFadeInPct;
        b.vibTailDropCents = vibTailDropCents;
    }
    syncNotesToAudio();
    repaint();
}

void ToneBlobAudioProcessorEditor::bakeVibratoToVoviousDraw() {
    auto* src = getPrimaryARASource();
    if (!src || src->detectedNotes.empty()) {
        vibPanelOpen = false;
        repaint();
        return;
    }
    int targetIdx = -1;
    if (primarySelectedIndex >= 0 && static_cast<size_t>(primarySelectedIndex) < src->detectedNotes.size())
        targetIdx = primarySelectedIndex;
    else if (!selectedNoteIndices.empty()) {
        const int first = *selectedNoteIndices.begin();
        if (first >= 0 && static_cast<size_t>(first) < src->detectedNotes.size()) targetIdx = first;
    } else {
        targetIdx = 0;
    }
    const double sr = std::max(8000.0, src->getSampleRate());
    pushUndo();
    auto& b = src->detectedNotes[static_cast<size_t>(targetIdx)];
    draftCurveBackup = b.customCurve;
    draftCurveNodes = bakeVibratoNodes(b, sr, vibDepthCents, vibOnsetPct, vibRateHz, vibNaturalPct, vibFadeInPct, vibTailDropCents);
    draftCurveNoteIndex = targetIdx;
    b.vibEnabled = false;
    b.customCurve = draftCurveNodes;
    selectedNoteIndices.clear();
    selectedNoteIndices.insert(targetIdx);
    primarySelectedIndex = targetIdx;
    vibPanelOpen = false;
    activeVibSlider = -1;
    hoveredVibBtn = -1;
    activeTool = ToolMode::Draw;
    voviousNoteIndex = -1;
    hoveredVoviousHandle = VoviousHandle::None;
    setMouseCursor(getActiveToolCursor());
    syncNotesToAudio();
    repaint();
}

void ToneBlobAudioProcessorEditor::paintVibratoPanel(juce::Graphics& g, int selectedCount) const {
    const auto p = getVibPanelBounds();

    // Soft drop shadow
    g.setColour(juce::Colour(0x70000000));
    g.fillRoundedRectangle(p.translated(0.0f, 6.0f), 8.0f);

    // Dark panel body matching web UI
    g.setColour(juce::Colour(0xff1c1f26));
    g.fillRoundedRectangle(p, 7.0f);
    g.setColour(juce::Colour(0xff353944));
    g.drawRoundedRectangle(p, 7.0f, 1.0f);

    // Header: orange vibrato icon + title + note count
    const float hx = p.getX() + 14.0f;
    const float hy = p.getY() + 18.0f;
    g.setColour(juce::Colour(0xffe67e32));
    for (int row = 0; row < 3; ++row) {
        juce::Path wp;
        const float wy = hy - 4.0f + static_cast<float>(row) * 4.0f;
        wp.startNewSubPath(hx, wy);
        wp.cubicTo(hx + 3.0f, wy - 3.0f, hx + 5.0f, wy + 3.0f, hx + 8.0f, wy);
        wp.cubicTo(hx + 10.0f, wy - 2.0f, hx + 12.0f, wy + 2.0f, hx + 14.0f, wy);
        g.strokePath(wp, juce::PathStrokeType(1.35f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(12.5f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8("Ch\u1ec9nh rung cu\u1ed1i ch\u1eef (Vibrato)"),
               static_cast<int>(hx + 20.0f), static_cast<int>(p.getY() + 7.0f), 220, 22, juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xff9aa0ad));
    g.setFont(juce::Font(11.0f, juce::Font::plain));
    g.drawText(juce::String(std::max(1, selectedCount)) + juce::String::fromUTF8(" n\u1ed1t"),
               static_cast<int>(p.getRight() - 62.0f), static_cast<int>(p.getY() + 7.0f), 48, 22, juce::Justification::centredRight);

    // Preview box
    const juce::Rectangle<float> pv(p.getX() + 14.0f, p.getY() + 36.0f, p.getWidth() - 28.0f, 70.0f);
    g.setColour(juce::Colour(0xff23262e));
    g.fillRoundedRectangle(pv, 4.0f);
    g.setColour(juce::Colour(0xff383c47));
    g.drawRoundedRectangle(pv, 4.0f, 1.0f);

    // Subtle horizontal grid lines inside preview
    g.setColour(juce::Colour(0x18ffffff));
    g.drawHorizontalLine(static_cast<int>(pv.getY() + pv.getHeight() * 0.28f), pv.getX() + 1.0f, pv.getRight() - 1.0f);
    g.drawHorizontalLine(static_cast<int>(pv.getCentreY()), pv.getX() + 1.0f, pv.getRight() - 1.0f);
    g.drawHorizontalLine(static_cast<int>(pv.getY() + pv.getHeight() * 0.72f), pv.getX() + 1.0f, pv.getRight() - 1.0f);

    // Magenta note blob silhouette
    const float bx1 = pv.getX() + 8.0f;
    const float bx2 = pv.getRight() - 8.0f;
    const float bLen = bx2 - bx1;
    const float bCy = pv.getCentreY();
    juce::Path blob;
    blob.startNewSubPath(bx1, bCy);
    for (int i = 0; i <= 48; ++i) {
        const float u = static_cast<float>(i) / 48.0f;
        const float env = std::sin(u * kPi) * 0.35f + (u > 0.05f && u < 0.92f ? 0.65f : 0.0f);
        const float h = 9.0f * std::min(1.0f, env);
        blob.lineTo(bx1 + u * bLen, bCy - h);
    }
    for (int i = 48; i >= 0; --i) {
        const float u = static_cast<float>(i) / 48.0f;
        const float env = std::sin(u * kPi) * 0.35f + (u > 0.05f && u < 0.92f ? 0.65f : 0.0f);
        const float h = 9.0f * std::min(1.0f, env);
        blob.lineTo(bx1 + u * bLen, bCy + h);
    }
    blob.closeSubPath();
    g.setColour(juce::Colour(0xc8a2186e));
    g.fillPath(blob);

    // Vertical dashed yellow onset line + label
    const float onsetFrac = std::clamp(vibOnsetPct / 100.0f, 0.0f, 0.85f);
    const float onsetX = bx1 + onsetFrac * bLen;
    const float dash[2] = { 3.0f, 3.0f };
    g.setColour(juce::Colour(0xffd4af37));
    g.drawDashedLine(juce::Line<float>(onsetX, pv.getY() + 6.0f, onsetX, pv.getBottom() - 6.0f), dash, 2, 1.0f);
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText(juce::String(static_cast<int>(std::round(vibOnsetPct))) + "%",
               static_cast<int>(onsetX + 3.0f), static_cast<int>(pv.getY() + 5.0f), 32, 12, juce::Justification::centredLeft);

    // White cosine-eased sine vibrato curve
    juce::Path curve;
    constexpr int kPvPts = 120;
    for (int i = 0; i <= kPvPts; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(kPvPts);
        float offsetSemi = 0.0f;
        if (u > onsetFrac && vibDepthCents > 0.1f) {
            const float span = std::max(0.05f, 1.0f - onsetFrac);
            const float localT = std::clamp((u - onsetFrac) / span, 0.0f, 1.0f);
            const float fadeFrac = std::clamp(vibFadeInPct / 100.0f, 0.08f, 1.0f);
            const float rawIn = std::clamp(localT / fadeFrac, 0.0f, 1.0f);
            const float fadeEnv = 0.5f - 0.5f * std::cos(rawIn * kPi);
            const float nat = std::clamp(vibNaturalPct / 100.0f, 0.0f, 1.0f);
            const float rateMod = 1.0f + nat * 0.08f * (localT - 0.3f);
            const float phase = 2.0f * kPi * vibRateHz * (localT * span * 1.15f) * rateMod;
            const float tailDrop = (vibTailDropCents / 100.0f) * localT * localT;
            offsetSemi = (vibDepthCents / 100.0f) * fadeEnv * std::sin(phase) + tailDrop;
        }
        const float px = bx1 + u * bLen;
        const float py = std::clamp(bCy - offsetSemi * 15.0f, pv.getY() + 5.0f, pv.getBottom() - 5.0f);
        if (i == 0) curve.startNewSubPath(px, py); else curve.lineTo(px, py);
    }
    g.setColour(juce::Colours::white);
    g.strokePath(curve, juce::PathStrokeType(1.65f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // 5 Preset buttons
    const char* presetLabels[5] = {
        "T\u1ef1 nhi\u00ean", "Ballad", "Pop", "R&B", "T\u1eaft rung"
    };
    g.setFont(juce::Font(11.0f, juce::Font::plain));
    for (int i = 0; i < 5; ++i) {
        const auto br = getVibPresetRect(i);
        const bool hov = (hoveredVibBtn == i);
        g.setColour(hov ? juce::Colour(0xff383d4a) : juce::Colour(0xff292d37));
        g.fillRoundedRectangle(br, 3.0f);
        g.setColour(hov ? juce::Colour(0xffe67e32) : juce::Colour(0xff424754));
        g.drawRoundedRectangle(br, 3.0f, 1.0f);
        g.setColour(juce::Colours::white);
        g.drawText(juce::String::fromUTF8(presetLabels[i]), br.toNearestInt(), juce::Justification::centred);
    }

    // Sliders
    auto drawSlider = [&](int idx, const char* labelUtf8, const juce::String& valText, float normVal) {
        const auto srRect = getVibSliderRect(idx);
        const bool isHalf = (idx >= 4);
        g.setFont(juce::Font(11.0f, juce::Font::plain));
        g.setColour(juce::Colour(0xffb8becb));
        g.drawText(juce::String::fromUTF8(labelUtf8),
                   static_cast<int>(srRect.getX()), static_cast<int>(srRect.getY() - 18.0f),
                   static_cast<int>(srRect.getWidth() * (isHalf ? 0.65f : 0.78f)), 16, juce::Justification::centredLeft);
        g.setColour(juce::Colours::white);
        g.setFont(juce::Font(11.0f, juce::Font::bold));
        g.drawText(valText,
                   static_cast<int>(srRect.getX() + srRect.getWidth() * (isHalf ? 0.62f : 0.72f)),
                   static_cast<int>(srRect.getY() - 18.0f),
                   static_cast<int>(srRect.getWidth() * (isHalf ? 0.38f : 0.28f)), 16, juce::Justification::centredRight);

        const float cy = srRect.getCentreY();
        const float tx1 = srRect.getX() + 5.0f;
        const float tx2 = srRect.getRight() - 5.0f;
        g.setColour(juce::Colour(0xff3c414d));
        g.fillRoundedRectangle(tx1, cy - 2.0f, tx2 - tx1, 4.0f, 2.0f);

        const float frac = std::clamp(normVal, 0.0f, 1.0f);
        const float thumbX = tx1 + frac * (tx2 - tx1);
        g.setColour(activeVibSlider == idx ? juce::Colour(0xffff9a47) : juce::Colour(0xffe67e32));
        g.fillEllipse(thumbX - 5.5f, cy - 5.5f, 11.0f, 11.0f);
        g.setColour(juce::Colour(0xff1c1f26));
        g.drawEllipse(thumbX - 5.5f, cy - 5.5f, 11.0f, 11.0f, 1.0f);
    };

    drawSlider(0, "C\u01b0\u1eddng \u0111\u1ed9 rung (Depth)",
               juce::String(static_cast<int>(std::round(vibDepthCents))) + juce::String::fromUTF8("\u00a2"),
               vibDepthCents / 120.0f);
    drawSlider(1, "B\u1eaft \u0111\u1ea7u rung (Onset)",
               juce::String(static_cast<int>(std::round(vibOnsetPct))) + "%",
               vibOnsetPct / 85.0f);
    drawSlider(2, "Nhanh / Ch\u1eadm (Rate)",
               juce::String(vibRateHz, 1) + " Hz",
               (vibRateHz - 2.5f) / 6.5f);
    drawSlider(3, "\u0110\u1ed9 t\u1ef1 nhi\u00ean (Naturalness)",
               juce::String(static_cast<int>(std::round(vibNaturalPct))) + "%",
               vibNaturalPct / 100.0f);
    drawSlider(4, "V\u00e0o m\u01b0\u1ee3t",
               juce::String(static_cast<int>(std::round(vibFadeInPct))) + "%",
               (vibFadeInPct - 10.0f) / 90.0f);
    drawSlider(5, "L\u01a1i \u0111u\u00f4i",
               (vibTailDropCents > 0.0f ? "+" : "") + juce::String(static_cast<int>(std::round(vibTailDropCents))) + juce::String::fromUTF8("\u00a2"),
               (vibTailDropCents + 45.0f) / 90.0f);

    // Subtle divider above footer
    g.setColour(juce::Colour(0xff2e323d));
    g.drawHorizontalLine(static_cast<int>(p.getBottom() - 50.0f), p.getX() + 14.0f, p.getRight() - 14.0f);

    // Footer buttons: Vẽ line (Vovious), Đóng, Áp dụng
    const auto bBake = getVibFooterBtnRect(0);
    g.setColour(hoveredVibBtn == 10 ? juce::Colour(0xff383d4a) : juce::Colour(0xff282c36));
    g.fillRoundedRectangle(bBake, 4.0f);
    g.setColour(hoveredVibBtn == 10 ? juce::Colour(0xffe67e32) : juce::Colour(0xff4a5060));
    g.drawRoundedRectangle(bBake, 4.0f, 1.0f);
    g.setColour(juce::Colours::white);
    g.setFont(juce::Font(11.0f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8("V\u1ebd line (Vovious)"), bBake.toNearestInt(), juce::Justification::centred);

    const auto bClose = getVibFooterBtnRect(1);
    if (hoveredVibBtn == 11) {
        g.setColour(juce::Colour(0xff2c303a));
        g.fillRoundedRectangle(bClose, 4.0f);
    }
    g.setColour(juce::Colour(0xffb8becb));
    g.setFont(juce::Font(11.5f, juce::Font::plain));
    g.drawText(juce::String::fromUTF8("\u0110\u00f3ng"), bClose.toNearestInt(), juce::Justification::centred);

    const auto bApply = getVibFooterBtnRect(2);
    g.setColour(hoveredVibBtn == 12 ? juce::Colour(0xfff28c3f) : juce::Colour(0xffe67e32));
    g.fillRoundedRectangle(bApply, 4.0f);
    g.setColour(juce::Colour(0xff14161c));
    g.setFont(juce::Font(11.5f, juce::Font::bold));
    g.drawText(juce::String::fromUTF8("\u00c1p d\u1ee5ng"), bApply.toNearestInt(), juce::Justification::centred);
}

// ============================================================================
// Crisp Vector Icons matching MelodyneToolIcons.tsx 1-to-1
// ============================================================================
void ToneBlobAudioProcessorEditor::drawToolIcon(juce::Graphics& g, ToolMode t,
                                                juce::Rectangle<float> r, juce::Colour col,
                                                float strokeBoost) const {
    const bool isHalo = strokeBoost > 0.0f;
    g.setColour(col);
    const float cx = r.getCentreX();
    const float cy = r.getCentreY();
    const float s = std::min(r.getWidth(), r.getHeight()) / 24.0f;
    auto px = [cx, s](float x) { return cx + (x - 12.0f) * s; };
    auto py = [cy, s](float y) { return cy + (y - 12.0f) * s; };
    const float baseW = std::max(1.25f, 1.85f * s) + strokeBoost;
    const juce::PathStrokeType st(baseW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    juce::Path p;

    switch (t) {
        case ToolMode::Main:
            p.startNewSubPath(px(6.5f), py(3.5f)); p.lineTo(px(17.5f), py(12.8f));
            p.lineTo(px(12.3f), py(13.7f)); p.lineTo(px(15.0f), py(19.6f));
            p.lineTo(px(12.4f), py(20.7f)); p.lineTo(px(9.8f), py(14.8f));
            p.lineTo(px(6.5f), py(18.0f)); p.closeSubPath();
            if (isHalo) g.strokePath(p, st);
            g.fillPath(p);
            return;
        case ToolMode::Pitch:
            p.startNewSubPath(px(12.0f), py(3.0f)); p.lineTo(px(12.0f), py(7.5f));
            p.startNewSubPath(px(9.5f), py(5.6f)); p.lineTo(px(12.0f), py(3.0f)); p.lineTo(px(14.5f), py(5.6f));
            p.startNewSubPath(px(12.0f), py(21.0f)); p.lineTo(px(12.0f), py(16.5f));
            p.startNewSubPath(px(9.5f), py(18.4f)); p.lineTo(px(12.0f), py(21.0f)); p.lineTo(px(14.5f), py(18.4f));
            g.strokePath(p, st);
            g.drawEllipse(px(7.6f), py(9.5f), 8.8f * s, 5.0f * s, std::max(1.2f, 1.9f * s) + strokeBoost);
            return;
        case ToolMode::Modulation:
            p.startNewSubPath(px(12.0f), py(3.0f)); p.lineTo(px(12.0f), py(21.0f));
            p.startNewSubPath(px(9.6f), py(5.4f)); p.lineTo(px(12.0f), py(3.0f)); p.lineTo(px(14.4f), py(5.4f));
            p.startNewSubPath(px(9.6f), py(18.6f)); p.lineTo(px(12.0f), py(21.0f)); p.lineTo(px(14.4f), py(18.6f));
            p.startNewSubPath(px(4.2f), py(13.0f));
            p.cubicTo(px(6.2f), py(7.5f), px(8.5f), py(16.5f), px(12.0f), py(12.0f));
            p.cubicTo(px(15.5f), py(7.5f), px(17.8f), py(16.5f), px(19.8f), py(11.0f));
            g.strokePath(p, st);
            return;
        case ToolMode::Drift:
            p.startNewSubPath(px(4.0f), py(15.2f));
            p.cubicTo(px(6.8f), py(15.2f), px(8.8f), py(9.2f), px(12.2f), py(9.2f));
            p.cubicTo(px(15.6f), py(9.2f), px(17.4f), py(14.8f), px(20.0f), py(14.8f));
            // Top down-pointing arrow
            p.startNewSubPath(px(6.2f), py(4.5f)); p.lineTo(px(6.2f), py(10.5f));
            p.startNewSubPath(px(4.4f), py(8.7f)); p.lineTo(px(6.2f), py(10.5f)); p.lineTo(px(8.0f), py(8.7f));
            // Bottom up-pointing arrow
            p.startNewSubPath(px(17.8f), py(19.5f)); p.lineTo(px(17.8f), py(13.5f));
            p.startNewSubPath(px(16.0f), py(15.3f)); p.lineTo(px(17.8f), py(13.5f)); p.lineTo(px(19.6f), py(15.3f));
            g.strokePath(p, st);
            return;
        case ToolMode::Formant:
            p.startNewSubPath(px(3.0f), py(18.5f)); p.lineTo(px(21.0f), py(18.5f));
            p.startNewSubPath(px(5.5f), py(18.5f)); p.lineTo(px(5.5f), py(9.5f));
            p.startNewSubPath(px(8.8f), py(18.5f)); p.lineTo(px(8.8f), py(13.0f));
            p.startNewSubPath(px(12.0f), py(18.5f)); p.lineTo(px(12.0f), py(6.5f));
            p.startNewSubPath(px(15.2f), py(18.5f)); p.lineTo(px(15.2f), py(11.5f));
            p.startNewSubPath(px(18.5f), py(18.5f)); p.lineTo(px(18.5f), py(15.0f));
            g.strokePath(p, juce::PathStrokeType(std::max(1.3f, 2.0f * s) + strokeBoost,
                                                 juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            return;
        case ToolMode::Amplitude:
            p.startNewSubPath(px(5.0f), py(4.0f)); p.lineTo(px(19.0f), py(4.0f));
            p.startNewSubPath(px(5.0f), py(20.0f)); p.lineTo(px(19.0f), py(20.0f));
            g.strokePath(p, juce::PathStrokeType(std::max(1.3f, 2.0f * s) + strokeBoost,
                                                 juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            p.clear();
            p.startNewSubPath(px(12.0f), py(7.5f)); p.lineTo(px(12.0f), py(16.5f));
            p.startNewSubPath(px(9.0f), py(10.2f)); p.lineTo(px(12.0f), py(7.5f)); p.lineTo(px(15.0f), py(10.2f));
            p.startNewSubPath(px(9.0f), py(13.8f)); p.lineTo(px(12.0f), py(16.5f)); p.lineTo(px(15.0f), py(13.8f));
            g.strokePath(p, st);
            return;
        case ToolMode::Sibilant:
            for (float yy = 4.0f; yy < 19.5f; yy += 4.2f) {
                p.startNewSubPath(px(5.0f), py(yy));
                p.lineTo(px(5.0f), py(std::min(20.0f, yy + 2.0f)));
            }
            p.startNewSubPath(px(11.0f), py(4.0f)); p.lineTo(px(11.0f), py(20.0f));
            p.startNewSubPath(px(14.5f), py(9.0f)); p.lineTo(px(14.5f), py(15.0f));
            p.startNewSubPath(px(17.5f), py(6.5f)); p.lineTo(px(17.5f), py(17.5f));
            p.startNewSubPath(px(20.5f), py(10.5f)); p.lineTo(px(20.5f), py(13.5f));
            p.startNewSubPath(px(7.5f), py(12.0f)); p.lineTo(px(10.0f), py(12.0f));
            g.strokePath(p, st);
            return;
        case ToolMode::Timing:
            if (isHalo) g.drawEllipse(px(9.7f), py(9.7f), 4.6f * s, 4.6f * s, strokeBoost);
            g.fillEllipse(px(9.7f), py(9.7f), 4.6f * s, 4.6f * s);
            p.startNewSubPath(px(3.5f), py(12.0f)); p.lineTo(px(9.2f), py(12.0f));
            p.startNewSubPath(px(6.0f), py(9.2f)); p.lineTo(px(3.5f), py(12.0f)); p.lineTo(px(6.0f), py(14.8f));
            p.startNewSubPath(px(20.5f), py(12.0f)); p.lineTo(px(14.8f), py(12.0f));
            p.startNewSubPath(px(18.0f), py(9.2f)); p.lineTo(px(20.5f), py(12.0f)); p.lineTo(px(18.0f), py(14.8f));
            g.strokePath(p, st);
            return;
        case ToolMode::Attack:
            if (isHalo) g.drawEllipse(px(9.8f), py(9.8f), 4.4f * s, 4.4f * s, strokeBoost);
            g.fillEllipse(px(9.8f), py(9.8f), 4.4f * s, 4.4f * s);
            p.startNewSubPath(px(12.0f), py(4.0f)); p.lineTo(px(12.0f), py(20.0f));
            p.startNewSubPath(px(9.8f), py(6.0f)); p.lineTo(px(12.0f), py(4.0f)); p.lineTo(px(14.2f), py(6.0f));
            p.startNewSubPath(px(9.8f), py(18.0f)); p.lineTo(px(12.0f), py(20.0f)); p.lineTo(px(14.2f), py(18.0f));
            p.startNewSubPath(px(4.0f), py(12.0f)); p.lineTo(px(20.0f), py(12.0f));
            p.startNewSubPath(px(6.0f), py(9.8f)); p.lineTo(px(4.0f), py(12.0f)); p.lineTo(px(6.0f), py(14.2f));
            p.startNewSubPath(px(18.0f), py(9.8f)); p.lineTo(px(20.0f), py(12.0f)); p.lineTo(px(18.0f), py(14.2f));
            g.strokePath(p, st);
            return;
        case ToolMode::Split:
            for (float yy = 4.0f; yy < 19.5f; yy += 4.6f) {
                p.startNewSubPath(px(12.0f), py(yy));
                p.lineTo(px(12.0f), py(std::min(20.0f, yy + 2.4f)));
            }
            p.startNewSubPath(px(3.5f), py(12.0f)); p.lineTo(px(9.0f), py(12.0f));
            p.startNewSubPath(px(6.2f), py(9.6f)); p.lineTo(px(9.0f), py(12.0f)); p.lineTo(px(6.2f), py(14.4f));
            p.startNewSubPath(px(20.5f), py(12.0f)); p.lineTo(px(15.0f), py(12.0f));
            p.startNewSubPath(px(17.8f), py(9.6f)); p.lineTo(px(15.0f), py(12.0f)); p.lineTo(px(17.8f), py(14.4f));
            g.strokePath(p, st);
            return;
        case ToolMode::Fade: {
            juce::Path trap;
            trap.startNewSubPath(px(5.5f), py(18.5f));
            trap.lineTo(px(9.5f), py(7.0f));
            trap.lineTo(px(14.5f), py(7.0f));
            trap.lineTo(px(18.5f), py(18.5f));
            if (!isHalo) {
                juce::Path trapFill(trap);
                trapFill.closeSubPath();
                g.setColour(col.withMultipliedAlpha(0.14f));
                g.fillPath(trapFill);
                g.setColour(col);
            }
            g.strokePath(trap, st);
            p.startNewSubPath(px(3.5f), py(18.5f)); p.lineTo(px(20.5f), py(18.5f));
            p.startNewSubPath(px(12.0f), py(7.0f)); p.lineTo(px(12.0f), py(18.5f));
            g.strokePath(p, st);
            return;
        }
        case ToolMode::Draw: {
            // Crisp slanted drafting pencil + subtle pitch wave (matches MelodyneToolIcons.tsx 1-to-1)
            juce::Path body;
            body.startNewSubPath(px(15.6f), py(4.0f));
            body.lineTo(px(20.0f), py(8.4f));
            body.lineTo(px(11.0f), py(17.4f));
            body.lineTo(px(3.5f), py(20.5f));
            body.lineTo(px(6.6f), py(13.0f));
            body.closeSubPath();
            if (!isHalo) {
                g.setColour(col.withMultipliedAlpha(0.16f));
                g.fillPath(body);
                g.setColour(col);
            }
            g.strokePath(body, st);

            juce::Path cap;
            cap.startNewSubPath(px(15.6f), py(4.0f));
            cap.cubicTo(px(16.8f), py(2.8f), px(18.8f), py(2.8f), px(20.0f), py(4.0f));
            cap.cubicTo(px(21.2f), py(5.2f), px(21.2f), py(7.2f), px(20.0f), py(8.4f));
            g.strokePath(cap, st);

            p.startNewSubPath(px(13.8f), py(5.8f)); p.lineTo(px(18.2f), py(10.2f));
            p.startNewSubPath(px(6.6f), py(13.0f)); p.lineTo(px(11.0f), py(17.4f));
            g.strokePath(p, st);

            juce::Path tip;
            tip.startNewSubPath(px(5.2f), py(16.4f));
            tip.lineTo(px(3.5f), py(20.5f));
            tip.lineTo(px(7.6f), py(18.8f));
            tip.closeSubPath();
            if (isHalo) g.strokePath(tip, st);
            g.fillPath(tip);

            juce::Path wave;
            wave.startNewSubPath(px(10.8f), py(20.8f));
            wave.cubicTo(px(13.6f), py(18.2f), px(16.6f), py(22.6f), px(20.6f), py(19.2f));
            g.strokePath(wave, juce::PathStrokeType(std::max(1.2f, 1.65f * s) + strokeBoost,
                                                     juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            return;
        }
        case ToolMode::Pan:
            // Authentic curved open hand matching MelodyneToolIcons.tsx 1-to-1
            p.startNewSubPath(px(8.5f), py(12.0f));
            p.lineTo(px(8.5f), py(6.2f));
            p.cubicTo(px(8.5f), py(5.4f), px(9.1f), py(4.8f), px(9.9f), py(4.8f));
            p.cubicTo(px(10.7f), py(4.8f), px(11.3f), py(5.4f), px(11.3f), py(6.2f));
            p.lineTo(px(11.3f), py(11.0f));

            p.startNewSubPath(px(11.3f), py(11.0f));
            p.lineTo(px(11.3f), py(5.0f));
            p.cubicTo(px(11.3f), py(4.2f), px(11.9f), py(3.6f), px(12.7f), py(3.6f));
            p.cubicTo(px(13.5f), py(3.6f), px(14.1f), py(4.2f), px(14.1f), py(5.0f));
            p.lineTo(px(14.1f), py(11.0f));

            p.startNewSubPath(px(14.1f), py(11.0f));
            p.lineTo(px(14.1f), py(6.3f));
            p.cubicTo(px(14.1f), py(5.5f), px(14.7f), py(4.9f), px(15.5f), py(4.9f));
            p.cubicTo(px(16.3f), py(4.9f), px(16.9f), py(5.5f), px(16.9f), py(6.3f));
            p.lineTo(px(16.9f), py(13.6f));
            p.cubicTo(px(16.9f), py(17.2f), px(14.8f), py(20.0f), px(11.8f), py(20.0f));
            p.cubicTo(px(9.1f), py(20.0f), px(7.2f), py(18.2f), px(6.1f), py(15.6f));
            p.lineTo(px(4.6f), py(12.2f));
            p.cubicTo(px(4.2f), py(11.4f), px(4.8f), py(10.6f), px(5.6f), py(10.6f));
            p.cubicTo(px(6.3f), py(10.6f), px(6.8f), py(11.0f), px(7.1f), py(11.6f));
            p.lineTo(px(8.5f), py(13.5f));
            g.strokePath(p, st);
            return;
        case ToolMode::Zoom:
            g.drawEllipse(px(5.0f), py(5.0f), 11.0f * s, 11.0f * s, std::max(1.25f, 1.85f * s) + strokeBoost);
            p.startNewSubPath(px(14.8f), py(14.8f)); p.lineTo(px(20.0f), py(20.0f));
            g.strokePath(p, juce::PathStrokeType(std::max(1.4f, 2.2f * s) + strokeBoost,
                                                 juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            return;
    }
}

// ============================================================================
// Organic Quadratic-Bezier Blob Path (ported directly from PitchCanvas.tsx!)
// ============================================================================
void ToneBlobAudioProcessorEditor::drawOrganicBlobPath(juce::Path& path, float x, float width,
                                                       float cy, float maxHalfH,
                                                       const std::vector<float>& peaks,
                                                       float gainScale,
                                                       bool flatLeft, bool flatRight) const {
    path.clear();
    const float effMaxHalfH = (width < 18.0f) ? std::min(maxHalfH, std::max(10.0f, width * 0.68f)) : maxHalfH;
    const int sampleCount = std::clamp(static_cast<int>(std::round(width / 4.5f)), 12, 48);
    std::vector<float> env(static_cast<size_t>(sampleCount), 4.0f);

    for (int i = 0; i < sampleCount; ++i) {
        const float t = sampleCount > 1 ? static_cast<float>(i) / static_cast<float>(sampleCount - 1) : 0.5f;
        float raw = 0.58f;
        if (!peaks.empty()) {
            const float fIdx = t * static_cast<float>(peaks.size() - 1);
            const size_t i0 = static_cast<size_t>(fIdx);
            const size_t i1 = std::min(peaks.size() - 1, i0 + 1);
            const float frac = fIdx - static_cast<float>(i0);
            raw = peaks[i0] * (1.0f - frac) + peaks[i1] * frac;
        }
        float edgeTaper = 1.0f;
        if (!flatLeft && t < 0.08f) edgeTaper = std::sin(((t / 0.08f) * kPi) * 0.5f);
        if (!flatRight && t > 0.92f) edgeTaper = std::sin((((1.0f - t) / 0.08f) * kPi) * 0.5f);

        const float organic = 0.88f + 0.12f * std::sin(t * kPi * 6.0f + static_cast<float>(i) * 0.45f);
        const float amp = std::clamp(raw * gainScale * organic, 0.18f, 1.06f) * edgeTaper;
        const float minH = ((flatLeft && i == 0) || (flatRight && i == sampleCount - 1)) ? effMaxHalfH * 0.50f : 2.5f;
        env[static_cast<size_t>(i)] = std::max(minH, amp * effMaxHalfH);
    }

    std::vector<juce::Point<float>> topPts(static_cast<size_t>(sampleCount));
    std::vector<juce::Point<float>> botPts(static_cast<size_t>(sampleCount));
    for (int i = 0; i < sampleCount; ++i) {
        const float prev = env[static_cast<size_t>(std::max(0, i - 1))];
        const float curr = env[static_cast<size_t>(i)];
        const float next = env[static_cast<size_t>(std::min(sampleCount - 1, i + 1))];
        const float sm = prev * 0.22f + curr * 0.56f + next * 0.22f;
        const float px = x + (sampleCount > 1 ? (static_cast<float>(i) / static_cast<float>(sampleCount - 1)) * width : 0.0f);
        topPts[static_cast<size_t>(i)] = { px, cy - sm };
        botPts[static_cast<size_t>(i)] = { px, cy + sm };
    }

    path.startNewSubPath(topPts.front());
    for (int i = 1; i < sampleCount - 1; ++i) {
        const auto& c = topPts[static_cast<size_t>(i)];
        const auto& n = topPts[static_cast<size_t>(i + 1)];
        path.quadraticTo(c.x, c.y, (c.x + n.x) * 0.5f, (c.y + n.y) * 0.5f);
    }
    path.lineTo(topPts.back());

    if (flatRight) {
        path.lineTo(botPts.back());
    } else {
        path.quadraticTo(topPts.back().x + 4.0f, cy, botPts.back().x, botPts.back().y);
    }

    for (int i = sampleCount - 2; i > 0; --i) {
        const auto& c = botPts[static_cast<size_t>(i)];
        const auto& n = botPts[static_cast<size_t>(i - 1)];
        path.quadraticTo(c.x, c.y, (c.x + n.x) * 0.5f, (c.y + n.y) * 0.5f);
    }
    path.lineTo(botPts.front());

    if (flatLeft) {
        path.closeSubPath();
    } else {
        path.quadraticTo(topPts.front().x - 4.0f, cy, topPts.front().x, topPts.front().y);
        path.closeSubPath();
    }
}

void ToneBlobAudioProcessorEditor::getTransitionArcGeometry(const toneblob::NoteBlob& a,
                                                            const toneblob::NoteBlob& b,
                                                            double sr,
                                                            const juce::Rectangle<float>& plot,
                                                            float& ax, float& ay, float& bx, float& by,
                                                            float& c1x, float& c2x) const noexcept {
    const float smoothPct = std::clamp(b.transitionSmoothPct, 0.0f, 100.0f);
    const float ax1 = timeToScreenX(static_cast<double>(a.startSample) / sr, plot);
    const float ax2 = timeToScreenX(static_cast<double>(a.endSample) / sr, plot);
    const float bx1 = timeToScreenX(static_cast<double>(b.startSample) / sr, plot);
    const float bx2 = timeToScreenX(static_cast<double>(b.endSample) / sr, plot);
    const float aW = std::max(12.0f, ax2 - ax1);
    const float bW = std::max(12.0f, bx2 - bx1);
    // Keep default (20%) short, calm and tight right near the note boundary
    const float pullA = std::min(aW * 0.34f, 2.5f + (smoothPct / 100.0f) * std::max(18.0f, aW * 0.28f));
    const float pullB = std::min(bW * 0.34f, 2.5f + (smoothPct / 100.0f) * std::max(18.0f, bW * 0.28f));
    ax = ax2 - pullA;
    ay = midiToScreenY(a.targetMidi, plot);
    bx = bx1 + pullB;
    by = midiToScreenY(b.targetMidi, plot);
    const float tension = 0.04f + (smoothPct / 100.0f) * 0.38f;
    c1x = ax + (bx - ax) * (0.5f - tension * 0.65f);
    c2x = bx - (bx - ax) * (0.5f - tension * 0.65f);
}

int ToneBlobAudioProcessorEditor::hitTestTransitionArc(juce::Point<float> pt,
                                                       const std::vector<toneblob::NoteBlob>& notes,
                                                       const juce::Rectangle<float>& plot, double sr) const noexcept {
    if (notes.size() < 2 || !plot.contains(pt)) return -1;
    int bestIdx = -1;
    float bestDistSq = 10.0f * 10.0f;
    for (size_t i = 0; i + 1 < notes.size(); ++i) {
        const auto& a = notes[i];
        const auto& b = notes[i + 1];
        if (static_cast<double>(b.startSample - a.endSample) / sr > 0.28) continue;
        float ax, ay, bx, by, c1x, c2x;
        getTransitionArcGeometry(a, b, sr, plot, ax, ay, bx, by, c1x, c2x);
        if (pt.x < std::min(ax, bx) - 10.0f || pt.x > std::max(ax, bx) + 10.0f) continue;
        for (int s = 0; s <= 18; ++s) {
            const float t = static_cast<float>(s) / 18.0f;
            // Only activate transition tool in the MIDDLE section between the 2 notes
            if (t < 0.30f || t > 0.70f) continue;
            const float u = 1.0f - t;
            const float px = u*u*u*ax + 3.0f*u*u*t*c1x + 3.0f*u*t*t*c2x + t*t*t*bx;
            const float py = u*u*u*ay + 3.0f*u*u*t*ay  + 3.0f*u*t*t*by  + t*t*t*by;
            const float dSq = (pt.x - px) * (pt.x - px) + (pt.y - py) * (pt.y - py);
            if (dSq < bestDistSq) { bestDistSq = dSq; bestIdx = static_cast<int>(i + 1); }
        }
    }
    return bestIdx;
}

int ToneBlobAudioProcessorEditor::hitTestNoteAt(juce::Point<float> pt,
                                                const std::vector<toneblob::NoteBlob>& notes,
                                                const juce::Rectangle<float>& plot, double sr,
                                                int& outEdge) const noexcept {
    outEdge = 0;
    if (!plot.contains(pt)) return -1;
    const float laneH = plot.getHeight() / std::max(1.0f, viewMaxMidi - viewMinMidi);
    const float halfH = std::max(14.0f, laneH * 0.95f);
    for (int i = static_cast<int>(notes.size()) - 1; i >= 0; --i) {
        const auto& n = notes[static_cast<size_t>(i)];
        const float x1 = timeToScreenX(static_cast<double>(n.startSample) / sr, plot);
        const float x2 = timeToScreenX(static_cast<double>(n.endSample) / sr, plot);
        const float cy = midiToScreenY(n.targetMidi, plot);
        if (pt.x >= x1 - 4.0f && pt.x <= x2 + 4.0f && std::abs(pt.y - cy) <= halfH) {
            if (std::abs(pt.x - x1) <= 8.0f) outEdge = -1;
            else if (std::abs(pt.x - x2) <= 8.0f) outEdge = 1;
            else outEdge = 0;
            return i;
        }
    }
    return -1;
}

// ============================================================================
// Vovious-style On-Note Hover Tool Overlay
// ============================================================================
juce::Rectangle<float> ToneBlobAudioProcessorEditor::getVoviousOverlayRect(const toneblob::NoteBlob& b,
                                                                           double sr,
                                                                           const juce::Rectangle<float>& plot) const noexcept {
    const float laneH = plot.getHeight() / std::max(1.0f, viewMaxMidi - viewMinMidi);
    const float x1 = timeToScreenX(static_cast<double>(b.startSample) / sr, plot);
    const float x2 = timeToScreenX(static_cast<double>(b.endSample) / sr, plot);
    const float bw = std::max(64.0f, x2 - x1 + 8.0f);
    const float cx = 0.5f * (x1 + x2);
    const float cy = midiToScreenY(b.targetMidi, plot);
    const float bh = std::clamp(laneH * 1.62f, 34.0f, 52.0f);
    return { cx - bw * 0.5f, cy - bh * 0.5f, bw, bh };
}

ToneBlobAudioProcessorEditor::VoviousHandle ToneBlobAudioProcessorEditor::hitTestVoviousHandle(
    juce::Point<float> pt, const toneblob::NoteBlob& b, double sr,
    const juce::Rectangle<float>& plot, bool& outInsideZone) const noexcept {
    const auto r = getVoviousOverlayRect(b, sr, plot);
    const juce::Rectangle<float> stickyZone(r.getX() - 14.0f, r.getY() - 14.0f, r.getWidth() + 28.0f, r.getHeight() + 44.0f);
    outInsideZone = stickyZone.contains(pt);
    if (!outInsideZone) return VoviousHandle::None;

    const float cx = r.getCentreX();
    const float cy = r.getCentreY();
    const float sideInset = std::min(18.0f, r.getWidth() * 0.20f);
    const float barX[3] = { r.getX() + sideInset, cx, r.getRight() - sideInset };
    const float halfHoriz = std::min(16.0f, (barX[1] - barX[0]) * 0.44f);

    // Two cleanly separated circular buttons beneath the bottom edge (centers 32px apart!)
    const float btnY = r.getBottom() + 16.0f;
    const float btnR = 12.5f;
    if (pt.getDistanceFrom({ cx - 16.0f, btnY }) <= btnR) return VoviousHandle::BtnAudition;
    if (pt.getDistanceFrom({ cx + 16.0f, btnY }) <= btnR) return VoviousHandle::BtnReset;

    // Top 3 horizontal handle bars (generous non-overlapping hit zones)
    if (std::abs(pt.y - r.getY()) <= 11.0f) {
        if (std::abs(pt.x - barX[0]) <= halfHoriz) return VoviousHandle::DriftTopL;
        if (std::abs(pt.x - barX[1]) <= halfHoriz) return VoviousHandle::GainTopC;
        if (std::abs(pt.x - barX[2]) <= halfHoriz) return VoviousHandle::FormantTopR;
    }

    // Bottom 3 handles (left bar, center dot, right bar)
    if (std::abs(pt.y - r.getBottom()) <= 11.0f) {
        if (std::abs(pt.x - barX[0]) <= halfHoriz) return VoviousHandle::SmoothBotL;
        if (std::abs(pt.x - barX[1]) <= halfHoriz) return VoviousHandle::ModBotC;
        if (std::abs(pt.x - barX[2]) <= halfHoriz) return VoviousHandle::FadeBotR;
    }

    // Side vertical trim bars
    if (std::abs(pt.y - cy) <= r.getHeight() * 0.46f) {
        if (std::abs(pt.x - r.getX()) <= 10.0f) return VoviousHandle::TrimL;
        if (std::abs(pt.x - r.getRight()) <= 10.0f) return VoviousHandle::TrimR;
    }

    return VoviousHandle::None;
}

void ToneBlobAudioProcessorEditor::paintVoviousOverlay(juce::Graphics& g, const toneblob::NoteBlob& b,
                                                       double sr, const juce::Rectangle<float>& plot) const {
    const auto r = getVoviousOverlayRect(b, sr, plot);
    const float cx = r.getCentreX();
    const float cy = r.getCentreY();
    const float sideInset = std::min(18.0f, r.getWidth() * 0.20f);
    const float corner = 4.5f;
    const bool isClassic = !darkMode;

    const juce::Colour frameBg = isClassic ? juce::Colour(0xc8242830) : juce::Colour(0xd414161b);
    const juce::Colour frameOuter = isClassic ? juce::Colour(0xe61c1f26) : juce::Colour(0xe0000000);
    const juce::Colour frameInner = juce::Colour(0xf2ffffff);
    const juce::Colour activeCol(0xffe67e32);

    auto handleCol = [&](VoviousHandle h) -> juce::Colour {
        if (activeVoviousHandle == h) return activeCol;
        if (hoveredVoviousHandle == h) return juce::Colour(0xffffb36b);
        return frameInner;
    };

    // Crisp compact L-corner brackets
    const float bracketL = std::min(10.0f, r.getWidth() * 0.14f);
    juce::Path corners;
    corners.startNewSubPath(r.getX(), r.getY() + corner + 3.5f);
    corners.lineTo(r.getX(), r.getY() + corner);
    corners.quadraticTo(r.getX(), r.getY(), r.getX() + corner, r.getY());
    corners.lineTo(r.getX() + bracketL, r.getY());
    corners.startNewSubPath(r.getRight() - bracketL, r.getY());
    corners.lineTo(r.getRight() - corner, r.getY());
    corners.quadraticTo(r.getRight(), r.getY(), r.getRight(), r.getY() + corner);
    corners.lineTo(r.getRight(), r.getY() + corner + 3.5f);
    corners.startNewSubPath(r.getRight(), r.getBottom() - corner - 3.5f);
    corners.lineTo(r.getRight(), r.getBottom() - corner);
    corners.quadraticTo(r.getRight(), r.getBottom(), r.getRight() - corner, r.getBottom());
    corners.lineTo(r.getRight() - bracketL, r.getBottom());
    corners.startNewSubPath(r.getX() + bracketL, r.getBottom());
    corners.lineTo(r.getX() + corner, r.getBottom());
    corners.quadraticTo(r.getX(), r.getBottom(), r.getX(), r.getBottom() - corner);
    corners.lineTo(r.getX(), r.getBottom() - corner - 3.5f);

    g.setColour(frameOuter);
    g.strokePath(corners, juce::PathStrokeType(2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(frameInner);
    g.strokePath(corners, juce::PathStrokeType(1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Compact slim pill bar handles (Drift | Gain | Formant)
    const float barW = 10.0f;
    const float barH = 2.8f;
    const float barX[3] = { r.getX() + sideInset, cx, r.getRight() - sideInset };
    const VoviousHandle topHandles[3] = { VoviousHandle::DriftTopL, VoviousHandle::GainTopC, VoviousHandle::FormantTopR };
    for (int i = 0; i < 3; ++i) {
        const bool isH = (hoveredVoviousHandle == topHandles[i] || activeVoviousHandle == topHandles[i]);
        const float w = isH ? barW + 2.5f : barW;
        const float h = isH ? barH + 1.0f : barH;
        const juce::Rectangle<float> hr(barX[i] - w * 0.5f, r.getY() - h * 0.5f, w, h);
        g.setColour(frameOuter);
        g.fillRoundedRectangle(hr.expanded(1.0f), 2.0f);
        g.setColour(handleCol(topHandles[i]));
        g.fillRoundedRectangle(hr, 1.5f);
    }

    // Bottom handles: Smooth (left bar) | Mod (center dot) | Fade (right bar)
    {
        const bool isSL = (hoveredVoviousHandle == VoviousHandle::SmoothBotL || activeVoviousHandle == VoviousHandle::SmoothBotL);
        const float lw = isSL ? barW + 2.5f : barW;
        const float lh = isSL ? barH + 1.0f : barH;
        const juce::Rectangle<float> hl(barX[0] - lw * 0.5f, r.getBottom() - lh * 0.5f, lw, lh);
        g.setColour(frameOuter);
        g.fillRoundedRectangle(hl.expanded(1.0f), 2.0f);
        g.setColour(handleCol(VoviousHandle::SmoothBotL));
        g.fillRoundedRectangle(hl, 1.5f);

        const bool isMC = (activeVoviousHandle == VoviousHandle::ModBotC || hoveredVoviousHandle == VoviousHandle::ModBotC);
        const float dotR = isMC ? 3.8f : 2.8f;
        g.setColour(frameOuter);
        g.fillEllipse(cx - dotR - 1.1f, r.getBottom() - dotR - 1.1f, (dotR + 1.1f) * 2.0f, (dotR + 1.1f) * 2.0f);
        g.setColour(handleCol(VoviousHandle::ModBotC));
        g.fillEllipse(cx - dotR, r.getBottom() - dotR, dotR * 2.0f, dotR * 2.0f);

        const bool isFR = (hoveredVoviousHandle == VoviousHandle::FadeBotR || activeVoviousHandle == VoviousHandle::FadeBotR);
        const float rw = isFR ? barW + 2.5f : barW;
        const float rh = isFR ? barH + 1.0f : barH;
        const juce::Rectangle<float> hrt(barX[2] - rw * 0.5f, r.getBottom() - rh * 0.5f, rw, rh);
        g.setColour(frameOuter);
        g.fillRoundedRectangle(hrt.expanded(1.0f), 2.0f);
        g.setColour(handleCol(VoviousHandle::FadeBotR));
        g.fillRoundedRectangle(hrt, 1.5f);
    }

    // Side vertical trim bars
    const float vBarH = std::min(13.0f, r.getHeight() * 0.38f);
    const bool isTL = (hoveredVoviousHandle == VoviousHandle::TrimL || activeVoviousHandle == VoviousHandle::TrimL);
    const bool isTR = (hoveredVoviousHandle == VoviousHandle::TrimR || activeVoviousHandle == VoviousHandle::TrimR);
    const juce::Rectangle<float> trimLRect(r.getX() - (isTL ? 1.9f : 1.4f), cy - vBarH * 0.5f, isTL ? 3.8f : 2.8f, vBarH);
    const juce::Rectangle<float> trimRRect(r.getRight() - (isTR ? 1.9f : 1.4f), cy - vBarH * 0.5f, isTR ? 3.8f : 2.8f, vBarH);
    g.setColour(frameOuter);
    g.fillRoundedRectangle(trimLRect.expanded(1.0f), 1.8f);
    g.fillRoundedRectangle(trimRRect.expanded(1.0f), 1.8f);
    g.setColour(handleCol(VoviousHandle::TrimL));
    g.fillRoundedRectangle(trimLRect, 1.4f);
    g.setColour(handleCol(VoviousHandle::TrimR));
    g.fillRoundedRectangle(trimRRect, 1.4f);

    // Compact well-separated circular action buttons (centers 32px apart so impossible to mis-click!)
    const float btnY = r.getBottom() + 16.0f;
    const float btnD = 17.5f;
    const juce::Rectangle<float> btnAudRect(cx - 16.0f - btnD * 0.5f, btnY - btnD * 0.5f, btnD, btnD);
    const juce::Rectangle<float> btnRstRect(cx + 16.0f - btnD * 0.5f, btnY - btnD * 0.5f, btnD, btnD);

    auto drawMiniBtn = [&](const juce::Rectangle<float>& br, VoviousHandle h) {
        const bool isHov = (hoveredVoviousHandle == h);
        g.setColour(isHov ? activeCol : frameBg);
        g.fillEllipse(br);
        g.setColour(isHov ? juce::Colours::white : juce::Colour(0xd9ffffff));
        g.drawEllipse(br, isHov ? 1.35f : 0.95f);
    };
    drawMiniBtn(btnAudRect, VoviousHandle::BtnAudition);
    drawMiniBtn(btnRstRect, VoviousHandle::BtnReset);

    // Sharp compact Headphones icon inside left button
    {
        const float hx = btnAudRect.getCentreX();
        const float hy = btnAudRect.getCentreY();
        juce::Path hp;
        hp.addCentredArc(hx, hy + 0.4f, 3.8f, 3.8f, 0.0f, -kPi * 0.9f, kPi * 0.9f, true);
        g.setColour(juce::Colours::white);
        g.strokePath(hp, juce::PathStrokeType(1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.fillRoundedRectangle(hx - 4.4f, hy + 0.2f, 2.0f, 3.5f, 0.7f);
        g.fillRoundedRectangle(hx + 2.4f, hy + 0.2f, 2.0f, 3.5f, 0.7f);
    }

    // Sharp compact Reset arrow icon inside right button
    {
        const float rx = btnRstRect.getCentreX();
        const float ry = btnRstRect.getCentreY();
        juce::Path rp;
        rp.addCentredArc(rx, ry, 3.6f, 3.6f, 0.0f, 0.35f, kPi * 1.85f, true);
        g.setColour(juce::Colours::white);
        g.strokePath(rp, juce::PathStrokeType(1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::Path arrow;
        arrow.addTriangle(rx + 2.0f, ry - 4.2f, rx + 4.6f, ry - 1.3f, rx + 0.9f, ry - 1.2f);
        g.fillPath(arrow);
    }

    // Subtle compact floating pill label identifying the hovered handle so user never mis-clicks
    if (activeVoviousHandle == VoviousHandle::None && hoveredVoviousHandle != VoviousHandle::None) {
        juce::String lbl;
        float lx = cx;
        float ly = r.getY() - 18.0f;
        switch (hoveredVoviousHandle) {
            case VoviousHandle::DriftTopL:   lbl = "Drift";   lx = barX[0]; ly = r.getY() - 16.0f; break;
            case VoviousHandle::GainTopC:    lbl = "Gain";    lx = barX[1]; ly = r.getY() - 16.0f; break;
            case VoviousHandle::FormantTopR: lbl = "Formant"; lx = barX[2]; ly = r.getY() - 16.0f; break;
            case VoviousHandle::SmoothBotL:  lbl = "Smooth";  lx = barX[0]; ly = r.getBottom() + 14.0f; break;
            case VoviousHandle::ModBotC:     lbl = "Mod";     lx = barX[1]; ly = r.getBottom() + 34.0f; break;
            case VoviousHandle::FadeBotR:    lbl = "Fade";    lx = barX[2]; ly = r.getBottom() + 14.0f; break;
            case VoviousHandle::TrimL:       lbl = "Trim";    lx = r.getX() - 22.0f; ly = cy; break;
            case VoviousHandle::TrimR:       lbl = "Trim";    lx = r.getRight() + 22.0f; ly = cy; break;
            case VoviousHandle::BtnAudition: lbl = "Listen";  lx = cx - 16.0f; ly = btnY + 18.0f; break;
            case VoviousHandle::BtnReset:    lbl = "Reset";   lx = cx + 16.0f; ly = btnY + 18.0f; break;
            default: break;
        }
        if (lbl.isNotEmpty()) {
            g.setFont(juce::Font(9.5f, juce::Font::bold));
            const float tw = g.getCurrentFont().getStringWidthFloat(lbl) + 10.0f;
            const juce::Rectangle<float> tr(std::clamp(lx - tw * 0.5f, plot.getX() + 2.0f, plot.getRight() - tw - 2.0f),
                                            std::clamp(ly - 8.0f, plot.getY() + 2.0f, plot.getBottom() - 18.0f),
                                            tw, 15.0f);
            g.setColour(juce::Colour(0xe6181a1f));
            g.fillRoundedRectangle(tr, 3.0f);
            g.setColour(juce::Colour(0xb0e67e32));
            g.drawRoundedRectangle(tr, 3.0f, 0.8f);
            g.setColour(juce::Colours::white);
            g.drawText(lbl, tr.toNearestInt(), juce::Justification::centred);
        }
    }
}

void ToneBlobAudioProcessorEditor::paintFloatingPalette(juce::Graphics& g) const {
    const auto pb = getPaletteBounds();
    const juce::String tip = (hoveredPaletteIndex >= 0 && hoveredPaletteIndex < kNumPaletteTools)
        ? juce::String(kToolLabels[hoveredPaletteIndex])
        : juce::String("Drag to tool & release right-click");

    g.setFont(juce::Font(11.0f, juce::Font::plain));
    const int tipW = std::max(150, static_cast<int>(g.getCurrentFont().getStringWidthFloat(tip)) + 16);
    const juce::Rectangle<float> tipRect(pb.getX(), std::max(2.0f, pb.getY() - 24.0f), static_cast<float>(tipW), 20.0f);
    g.setColour(juce::Colour(0xee181a1f));
    g.fillRoundedRectangle(tipRect, 2.0f);
    g.setColour(juce::Colour(0xff5f646e));
    g.drawRoundedRectangle(tipRect, 2.0f, 1.0f);
    g.setColour(juce::Colour(0xfff5f7fa));
    g.drawText(tip, tipRect.reduced(6.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft);

    // Shadow behind occupied grid cells
    for (int r = 0; r < kPaletteRows; ++r) {
        for (int c = 0; c < kPaletteCols; ++c) {
            if (kPaletteGrid[r][c] < 0) continue;
            const juce::Rectangle<float> cell(pb.getX() + static_cast<float>(c * kPaletteCell),
                                              pb.getY() + static_cast<float>(r * kPaletteCell),
                                              static_cast<float>(kPaletteCell),
                                              static_cast<float>(kPaletteCell));
            g.setColour(juce::Colour(0x50000000));
            g.fillRect(cell.translated(2.0f, 3.0f));
        }
    }

    for (int r = 0; r < kPaletteRows; ++r) {
        for (int c = 0; c < kPaletteCols; ++c) {
            const int id = kPaletteGrid[r][c];
            if (id < 0) continue;
            const auto toolId = kAllTools[id];
            const juce::Rectangle<float> cell(pb.getX() + static_cast<float>(c * kPaletteCell),
                                              pb.getY() + static_cast<float>(r * kPaletteCell),
                                              static_cast<float>(kPaletteCell),
                                              static_cast<float>(kPaletteCell));
            const bool isHov = (id == hoveredPaletteIndex);
            const bool isAct = (toolId == activeTool);
            if (isHov) {
                g.setColour(juce::Colour(0xff3c78d8));
                g.fillRect(cell);
            } else if (isAct) {
                g.setColour(juce::Colours::white);
                g.fillRect(cell);
            } else {
                juce::ColourGradient grad(juce::Colour(0xfff1f2f4), cell.getX(), cell.getY(),
                                          juce::Colour(0xffcacdd3), cell.getX(), cell.getBottom(), false);
                grad.addColour(0.5, juce::Colour(0xffe2e4e8));
                g.setGradientFill(grad);
                g.fillRect(cell);
            }
            g.setColour(isAct ? juce::Colour(0xffe67e32) : juce::Colour(0xff747982));
            g.drawRect(cell, isAct ? 2.0f : 0.9f);
            drawToolIcon(g, toolId, cell.reduced(9.0f), isHov ? juce::Colours::white : juce::Colour(0xff17191e));

            if (kToolHasSub[id]) {
                juce::Path tri;
                const float rx = cell.getRight() - 3.5f;
                const float ry = cell.getBottom() - 3.5f;
                tri.startNewSubPath(rx, ry);
                tri.lineTo(rx - 4.0f, ry);
                tri.lineTo(rx, ry - 4.0f);
                tri.closeSubPath();
                g.setColour(isHov ? juce::Colours::white : juce::Colour(0xff1d2026));
                g.fillPath(tri);
            }
        }
    }
}

// ============================================================================
// Main Paint — Authentic MeLửa-dyne Studio (Classic Light / Dark Studio)
// ============================================================================
void ToneBlobAudioProcessorEditor::paint(juce::Graphics& g) {
    const auto params = audioProcessor.readPitchParams();
    const bool isClassic = !darkMode;
    const float W = static_cast<float>(getWidth());
    const float H = static_cast<float>(getHeight());

    g.fillAll(adjustBgColour(isClassic ? juce::Colour(0xfff5f6f8) : juce::Colour(0xff131417), isClassic));

    auto* src = getPrimaryARASource();
    const double sr = src ? std::max(8000.0, src->getSampleRate()) : 48000.0;

    // 1. Menu Bar (26px)
    g.setColour(isClassic ? juce::Colour(0xffececef) : juce::Colour(0xff181a1f));
    g.fillRect(0.0f, 0.0f, W, kMenuBarH);
    g.setColour(isClassic ? juce::Colour(0xffb4b7be) : juce::Colour(0xff2a2e37));
    g.drawHorizontalLine(static_cast<int>(kMenuBarH) - 1, 0.0f, W);

    // Subtle keyboard shortcuts icon button beside brand wordmark
    {
        const auto kr = getShortcutsToggleRect();
        g.setColour(shortcutsPanelOpen
            ? juce::Colour(0xffe67e32)
            : (isClassic ? juce::Colour(0xffdcdee2) : juce::Colour(0xff23262e)));
        g.fillRoundedRectangle(kr, 3.0f);
        g.setColour(shortcutsPanelOpen
            ? juce::Colour(0xffb85c1b)
            : (isClassic ? juce::Colour(0xffa5a8b0) : juce::Colour(0xff383c47)));
        g.drawRoundedRectangle(kr, 3.0f, 1.0f);
        const juce::Colour kc = shortcutsPanelOpen
            ? juce::Colour(0xff14161c)
            : (isClassic ? juce::Colour(0xff373c46) : juce::Colour(0xffcfd4de));
        g.setColour(kc);
        g.drawRoundedRectangle(kr.reduced(4.0f, 4.0f), 1.5f, 1.1f);
        for (int i = 0; i < 3; ++i)
            g.fillRect(kr.getX() + 6.5f + static_cast<float>(i) * 4.0f, kr.getY() + 6.5f, 2.2f, 2.0f);
        g.fillRect(kr.getX() + 7.5f, kr.getY() + 10.0f, 9.0f, 1.8f);
    }

    // Classic MeLửa-dyne studio wordmark — red "Lửa" only
    {
        const int rx = getWidth();
        const int my = static_cast<int>(kMenuBarH);
        const juce::Colour baseInk = isClassic ? juce::Colour(0xff242830) : juce::Colour(0xfff2f4f7);
        const juce::Colour redInk = isClassic ? juce::Colour(0xffdc2626) : juce::Colour(0xffef4444);
        const juce::Font boldFont(12.5f, juce::Font::bold);
        g.setFont(boldFont);
        g.setColour(baseInk);
        g.drawText("Me", rx - 166, 0, 22, my, juce::Justification::centredRight);
        g.setColour(redInk);
        g.drawText(juce::String::fromUTF8("L\u1eeda"), rx - 144, 0, 24, my, juce::Justification::centredLeft);
        g.setColour(baseInk);
        g.drawText("-dyne", rx - 120, 0, 36, my, juce::Justification::centredLeft);
        g.setColour(isClassic ? juce::Colour(0xff555b66) : juce::Colour(0xff8e96a6));
        g.setFont(juce::Font(11.0f, juce::Font::plain));
        g.drawText("studio", rx - 83, 0, 37, my, juce::Justification::centredLeft);
        g.setColour(isClassic ? juce::Colour(0xff727885) : juce::Colour(0xff6b7280));
        g.setFont(juce::Font(9.5f, juce::Font::plain));
        g.drawText("v1.2.6", rx - 46, 0, 38, my, juce::Justification::centredRight);
    }

    // 2. Main Toolbar (42px)
    g.setColour(isClassic ? juce::Colour(0xffd0d2d7) : juce::Colour(0xff1a1c21));
    g.fillRect(0.0f, kMenuBarH, W, kToolbarH);
    g.setColour(isClassic ? juce::Colour(0xffa5a8b0) : juce::Colour(0xff2a2e37));
    g.drawHorizontalLine(static_cast<int>(kMenuBarH + kToolbarH) - 1, 0.0f, W);

    // Track list toggle icon button
    {
        const auto tr = getTrackToggleRect();
        g.setColour(showTrackRail
            ? juce::Colours::white
            : (isClassic ? juce::Colour(0xffdcdee2) : juce::Colour(0xff20232a)));
        g.fillRoundedRectangle(tr, 2.0f);
        g.setColour(showTrackRail
            ? juce::Colour(0xff98643a)
            : (isClassic ? juce::Colour(0xffa7aab2) : juce::Colour(0xff2e333e)));
        g.drawRoundedRectangle(tr, 2.0f, 1.0f);
        const juce::Colour ic = showTrackRail ? juce::Colour(0xffc9591d) : (isClassic ? juce::Colour(0xff22252b) : juce::Colour(0xffcfd4de));
        g.setColour(ic);
        g.drawRect(tr.reduced(6.5f, 7.0f), 1.3f);
        g.drawVerticalLine(static_cast<int>(tr.getX() + 10.5f), tr.getY() + 7.5f, tr.getBottom() - 7.5f);
    }

    // BPM chip (synced from Cubase host) + compact Phrase Play/Stop audition button
    {
        const juce::Rectangle<float> bpmRect(194.0f, kMenuBarH + 8.0f, 44.0f, 26.0f);
        if (bpmRect.getRight() < modeStripX - 4.0f || (!showModeStrip && bpmRect.getRight() < toolStripX - 4.0f)) {
            g.setColour(isClassic ? juce::Colour(0xffc7cad0) : juce::Colour(0xff14161a));
            g.fillRoundedRectangle(bpmRect, 2.0f);
            g.setColour(isClassic ? juce::Colour(0xff9fa3ab) : juce::Colour(0xff2f3440));
            g.drawRoundedRectangle(bpmRect, 2.0f, 1.0f);
            g.setColour(isClassic ? juce::Colour(0xff1f2329) : juce::Colour(0xffcfd4de));
            g.setFont(juce::Font(11.0f, juce::Font::plain));
            g.drawText(juce::String(static_cast<int>(std::round(hostBpm))), bpmRect.toNearestInt(), juce::Justification::centred);
        }

        const auto pr = getPlayToggleRect();
        const bool anyPlaying = editorIsPlaying || lastTimerHostPlaying;
        if (pr.getRight() < modeStripX - 4.0f || (!showModeStrip && pr.getRight() < toolStripX - 4.0f)) {
            g.setColour(anyPlaying
                ? juce::Colour(0xffe67e32)
                : (isClassic ? juce::Colour(0xffdcdee2) : juce::Colour(0xff20232a)));
            g.fillRoundedRectangle(pr, 2.0f);
            g.setColour(anyPlaying
                ? juce::Colour(0xffa94e16)
                : (isClassic ? juce::Colour(0xff9fa3ab) : juce::Colour(0xff2f3440)));
            g.drawRoundedRectangle(pr, 2.0f, 1.0f);
            g.setColour(anyPlaying
                ? juce::Colours::white
                : (isClassic ? juce::Colour(0xff22252b) : juce::Colour(0xffcfd4de)));
            const float pcx = pr.getCentreX();
            const float pcy = pr.getCentreY();
            if (anyPlaying) {
                g.fillRect(pcx - 4.0f, pcy - 4.0f, 8.0f, 8.0f);
            } else {
                juce::Path tri;
                tri.addTriangle(pcx - 3.5f, pcy - 5.0f, pcx + 5.0f, pcy, pcx - 3.5f, pcy + 5.0f);
                g.fillPath(tri);
            }
        }

        // Note Audition On/Off Speaker toggle button
        const auto ar = getAuditionToggleRect();
        if (ar.getRight() < modeStripX - 4.0f || (!showModeStrip && ar.getRight() < toolStripX - 4.0f)) {
            g.setColour(noteAuditionEnabled
                ? (isClassic ? juce::Colour(0xfffdebd8) : juce::Colour(0xff382515))
                : (isClassic ? juce::Colour(0xffdcdee2) : juce::Colour(0xff20232a)));
            g.fillRoundedRectangle(ar, 2.0f);
            g.setColour(noteAuditionEnabled
                ? juce::Colour(0xffd9772c)
                : (isClassic ? juce::Colour(0xff9fa3ab) : juce::Colour(0xff2f3440)));
            g.drawRoundedRectangle(ar, 2.0f, 1.0f);
            const juce::Colour sc = noteAuditionEnabled
                ? (isClassic ? juce::Colour(0xffb54f12) : juce::Colour(0xfff5a05a))
                : (isClassic ? juce::Colour(0xff6b7280) : juce::Colour(0xff7f8796));
            g.setColour(sc);
            const float scx = ar.getCentreX();
            const float scy = ar.getCentreY();
            juce::Path spk;
            spk.startNewSubPath(scx - 5.5f, scy - 2.2f);
            spk.lineTo(scx - 3.0f, scy - 2.2f);
            spk.lineTo(scx - 0.2f, scy - 4.8f);
            spk.lineTo(scx - 0.2f, scy + 4.8f);
            spk.lineTo(scx - 3.0f, scy + 2.2f);
            spk.lineTo(scx - 5.5f, scy + 2.2f);
            spk.closeSubPath();
            g.fillPath(spk);
            if (noteAuditionEnabled) {
                juce::Path w1, w2;
                w1.addCentredArc(scx + 0.6f, scy, 2.6f, 2.6f, 0.0f, -0.85f, 0.85f, true);
                w2.addCentredArc(scx + 0.6f, scy, 5.1f, 5.1f, 0.0f, -0.85f, 0.85f, true);
                g.strokePath(w1, juce::PathStrokeType(1.25f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.strokePath(w2, juce::PathStrokeType(1.25f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            } else {
                g.drawLine(scx + 1.8f, scy - 2.8f, scx + 6.0f, scy + 2.8f, 1.3f);
                g.drawLine(scx + 6.0f, scy - 2.8f, scx + 1.8f, scy + 2.8f, 1.3f);
            }
        }

        // Solo (S) toggle button: OFF = play in sync with music, ON = Space solos vocal inside VST
        const auto srBtn = getSoloToggleRect();
        if (srBtn.getRight() < modeStripX - 4.0f || (!showModeStrip && srBtn.getRight() < toolStripX - 4.0f)) {
            g.setColour(soloMode
                ? juce::Colour(0xffe67e32)
                : (isClassic ? juce::Colour(0xffdcdee2) : juce::Colour(0xff20232a)));
            g.fillRoundedRectangle(srBtn, 2.0f);
            g.setColour(soloMode
                ? juce::Colour(0xffa94e16)
                : (isClassic ? juce::Colour(0xff9fa3ab) : juce::Colour(0xff2f3440)));
            g.drawRoundedRectangle(srBtn, 2.0f, 1.0f);
            g.setColour(soloMode
                ? juce::Colours::white
                : (isClassic ? juce::Colour(0xff4a5160) : juce::Colour(0xffcfd4de)));
            g.setFont(juce::Font(11.5f, juce::Font::bold));
            g.drawText("S", srBtn.toNearestInt(), juce::Justification::centred);
        }
    }

    // Iconic 3-button Mode Box (Tuned / Original Bypass / # Scale Snap)
    if (showModeStrip) {
        const juce::Rectangle<float> modeBox(modeStripX, kMenuBarH + 8.0f, 78.0f, 26.0f);
        g.setColour(isClassic ? juce::Colour(0xffe2e3e7) : juce::Colour(0xff20232a));
        g.fillRoundedRectangle(modeBox, 2.0f);

        // Button 0: Tuned blobs
        const auto m0 = getModeToggleRect(0);
        if (!isBypassed) {
            g.setColour(isClassic ? juce::Colours::white : juce::Colour(0xff2c2f38));
            g.fillRect(m0.reduced(1.0f));
            g.setColour(juce::Colour(0xffb56534));
            g.drawRect(m0.reduced(0.8f), 1.2f);
        }
        g.setColour(juce::Colour(0xffe67e32));
        g.fillEllipse(m0.getX() + 5.0f, m0.getY() + 12.0f, 9.0f, 5.2f);
        g.setColour(juce::Colour(0xffffd966));
        g.fillEllipse(m0.getX() + 11.5f, m0.getY() + 7.5f, 8.2f, 4.8f);
        g.setColour(juce::Colour(0xff8f135c));
        g.drawEllipse(m0.getX() + 5.0f, m0.getY() + 12.0f, 9.0f, 5.2f, 1.0f);
        g.drawEllipse(m0.getX() + 11.5f, m0.getY() + 7.5f, 8.2f, 4.8f, 1.0f);

        // Button 1: Bypass dashed oval
        const auto m1 = getModeToggleRect(1);
        if (isBypassed) {
            g.setColour(isClassic ? juce::Colours::white : juce::Colour(0xff2c2f38));
            g.fillRect(m1.reduced(1.0f));
            g.setColour(juce::Colour(0xff2f6ca8));
            g.drawRect(m1.reduced(0.8f), 1.2f);
        }
        g.setColour(isClassic ? juce::Colour(0xff5c6370) : juce::Colour(0xff8b93a2));
        {
            juce::Path oval, dashedOval;
            oval.addEllipse(m1.getCentreX() - 5.5f, m1.getCentreY() - 3.0f, 11.0f, 6.0f);
            const float dashLen[2] = { 2.4f, 1.8f };
            juce::PathStrokeType(1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)
                .createDashedStroke(dashedOval, oval, dashLen, 2);
            g.strokePath(dashedOval, juce::PathStrokeType(1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Button 2: # Scale Snap
        const auto m2 = getModeToggleRect(2);
        if (snapToScale) {
            g.setColour(isClassic ? juce::Colour(0xffdff2e8) : juce::Colour(0xff1e3a2f));
            g.fillRect(m2.reduced(1.0f));
        }
        g.setColour(snapToScale ? (isClassic ? juce::Colour(0xff1c6b47) : juce::Colour(0xff6ee7b7))
                                : (isClassic ? juce::Colour(0xff6c7280) : juce::Colour(0xff8b93a2)));
        g.setFont(juce::Font(11.5f, juce::Font::bold));
        g.drawText("#", m2.toNearestInt(), juce::Justification::centred);

        g.setColour(isClassic ? juce::Colour(0xff9ea2aa) : juce::Colour(0xff2e333e));
        g.drawRoundedRectangle(modeBox, 2.0f, 1.0f);
        g.drawVerticalLine(static_cast<int>(m1.getX()), modeBox.getY(), modeBox.getBottom());
        g.drawVerticalLine(static_cast<int>(m2.getX()), modeBox.getY(), modeBox.getBottom());
    }

    // Classic 7-Tool Beveled Strip matching TopBar.tsx 1-to-1
    {
        const juce::Rectangle<float> stripRect(toolStripX, kMenuBarH + 8.0f, static_cast<float>(kNumStripTools) * 27.0f, 26.0f);
        {
            juce::Graphics::ScopedSaveState ss(g);
            juce::Path clipPath;
            clipPath.addRoundedRectangle(stripRect, 2.0f);
            g.reduceClipRegion(clipPath);
            for (int i = 0; i < kNumStripTools; ++i) {
                const auto r = getToolButtonRect(i);
                const bool active = (kStripOrder[i] == activeTool);
                if (active) {
                    g.setColour(isClassic ? juce::Colours::white : juce::Colour(0xffe67e32));
                    g.fillRect(r);
                    if (isClassic) {
                        g.setColour(juce::Colour(0xffe67e32));
                        g.fillRect(r.getX(), r.getBottom() - 2.5f, r.getWidth(), 2.5f);
                    }
                } else if (isClassic) {
                    juce::ColourGradient tg(juce::Colour(0xfff3f4f6), r.getX(), r.getY(),
                                              juce::Colour(0xffcccfd5), r.getX(), r.getBottom(), false);
                    tg.addColour(0.5, juce::Colour(0xffe4e6ea));
                    g.setGradientFill(tg);
                    g.fillRect(r);
                } else {
                    g.setColour(juce::Colour(0xff20232a));
                    g.fillRect(r);
                }
                if (i > 0) {
                    g.setColour(isClassic ? juce::Colour(0xffabafb7) : juce::Colour(0xff343946));
                    g.drawVerticalLine(static_cast<int>(r.getX()), r.getY(), r.getBottom());
                }
                const juce::Colour ic = active
                    ? (isClassic ? juce::Colour(0xff111317) : juce::Colour(0xff131417))
                    : (isClassic ? juce::Colour(0xff1a1d22) : juce::Colour(0xffcfd4de));
                drawToolIcon(g, kStripOrder[i], r.reduced(5.0f, 4.5f), ic);
            }
        }
        g.setColour(isClassic ? juce::Colour(0xff8a8e96) : juce::Colour(0xff383d49));
        g.drawRoundedRectangle(stripRect, 2.0f, 1.0f);
    }

    // Inline recessed Note Readouts (matching TopBar.tsx "-" boxes)
    if (showReadouts) {
        juce::String pitchTxt = "-";
        juce::String formTxt = "-";
        if (src != nullptr && primarySelectedIndex >= 0 && static_cast<size_t>(primarySelectedIndex) < src->detectedNotes.size()) {
            const auto& sel = src->detectedNotes[static_cast<size_t>(primarySelectedIndex)];
            pitchTxt = formatMidiLabel(sel.targetMidi);
            formTxt = (sel.formantShift >= 0.0f ? "+" : "") + juce::String(sel.formantShift, 1) + "st";
        }
        const juce::Rectangle<float> r1(readoutX, kMenuBarH + 9.0f, 68.0f, 24.0f);
        const juce::Rectangle<float> r2(readoutX + 72.0f, kMenuBarH + 9.0f, 52.0f, 24.0f);
        g.setColour(isClassic ? juce::Colour(0xffc7cad0) : juce::Colour(0xff14161a));
        g.fillRoundedRectangle(r1, 2.0f); g.fillRoundedRectangle(r2, 2.0f);
        g.setColour(isClassic ? juce::Colour(0xff9fa3ab) : juce::Colour(0xff2d323d));
        g.drawRoundedRectangle(r1, 2.0f, 1.0f); g.drawRoundedRectangle(r2, 2.0f, 1.0f);
        g.setColour(isClassic ? juce::Colour(0xff1f2329) : juce::Colour(0xffcfd4de));
        g.setFont(juce::Font(10.5f, juce::Font::plain));
        g.drawText(pitchTxt, r1.toNearestInt(), juce::Justification::centred);
        g.drawText(formTxt, r2.toNearestInt(), juce::Justification::centred);
    }

    // 4 Compact Macro Icon Buttons (Pitch / Time / Level / Vibrato)
    for (int i = 0; i < 4; ++i) {
        const auto mr = getMacroBtnRect(i);
        g.setColour(isClassic ? juce::Colour(0xffdcdee2) : juce::Colour(0xff20232a));
        g.fillRoundedRectangle(mr, 2.0f);
        g.setColour(isClassic ? juce::Colour(0xffa7aab2) : juce::Colour(0xff2e333e));
        g.drawRoundedRectangle(mr, 2.0f, 1.0f);
        g.setColour(isClassic ? juce::Colour(0xff22252b) : juce::Colour(0xffcfd4de));
        const float cx = mr.getCentreX();
        const float cy = mr.getCentreY();
        if (i == 0) {
            // Pitch macro sliders icon
            g.drawLine(cx - 5, cy - 3.5f, cx + 5, cy - 3.5f, 1.3f);
            g.drawLine(cx - 5, cy + 3.5f, cx + 5, cy + 3.5f, 1.3f);
            g.fillEllipse(cx - 1.5f, cy - 5.5f, 4.0f, 4.0f);
            g.fillEllipse(cx + 0.5f, cy + 1.5f, 4.0f, 4.0f);
        } else if (i == 1) {
            // Time clock icon
            g.drawEllipse(cx - 5.2f, cy - 5.2f, 10.4f, 10.4f, 1.3f);
            g.drawLine(cx, cy, cx, cy - 3.2f, 1.3f);
            g.drawLine(cx, cy, cx + 2.8f, cy + 1.2f, 1.3f);
        } else if (i == 2) {
            // Leveling pulse icon
            juce::Path p;
            p.startNewSubPath(cx - 6, cy); p.lineTo(cx - 3, cy); p.lineTo(cx - 1, cy - 4.5f);
            p.lineTo(cx + 1.5f, cy + 4.5f); p.lineTo(cx + 3.5f, cy); p.lineTo(cx + 6, cy);
            g.strokePath(p, juce::PathStrokeType(1.3f));
        } else {
            // Vibrato waves icon
            juce::Path p;
            p.startNewSubPath(cx - 6, cy);
            p.cubicTo(cx - 4, cy - 5, cx - 2, cy + 5, cx, cy);
            p.cubicTo(cx + 2, cy - 5, cx + 4, cy + 5, cx + 6, cy);
            g.strokePath(p, juce::PathStrokeType(1.35f));
        }
    }

    // 3. Left Track Rail (matching Melodyne Studio track list)
    const float railW = (showTrackRail && !isCompactWidth) ? kTrackRailW : 0.0f;
    const auto plot = getEditorPlotBounds();

    if (railW > 0.0f) {
        g.setColour(isClassic ? juce::Colour(0xffd0d3d8) : juce::Colour(0xff17191e));
        g.fillRect(0.0f, kMenuBarH + kToolbarH, railW, H - kMenuBarH - kToolbarH);

        // Rail Header aligned with Time Ruler
        g.setColour(isClassic ? juce::Colour(0xffd9dce1) : juce::Colour(0xff1b1e24));
        g.fillRect(0.0f, kMenuBarH + kToolbarH, railW, kTimeRulerH);
        g.setColour(isClassic ? juce::Colour(0xff525866) : juce::Colour(0xff8b92a1));
        g.setFont(juce::Font(10.0f, juce::Font::bold));
        g.drawText("TRACKS", 10, static_cast<int>(kMenuBarH + kToolbarH), static_cast<int>(railW) - 16, static_cast<int>(kTimeRulerH), juce::Justification::centredLeft);
        g.setColour(isClassic ? juce::Colour(0xff9fa4ae) : juce::Colour(0xff2a2e37));
        g.drawHorizontalLine(static_cast<int>(plot.getY()) - 1, 0.0f, railW);

        // Track card with crisp orange left accent bar
        const juce::Rectangle<float> card(6.0f, plot.getY() + 8.0f, railW - 12.0f, 52.0f);
        g.setColour(isClassic ? juce::Colour(0xffeceef2) : juce::Colour(0xff20232b));
        g.fillRoundedRectangle(card, 3.0f);
        g.setColour(juce::Colour(0xffe67e32));
        g.fillRoundedRectangle(card.withWidth(3.5f), 2.0f);
        g.setColour(isClassic ? juce::Colour(0xffa4a9b3) : juce::Colour(0xff303542));
        g.drawRoundedRectangle(card, 3.0f, 0.9f);

        g.setColour(isClassic ? juce::Colour(0xff1a1d24) : juce::Colour(0xfff2f4f7));
        g.setFont(juce::Font(11.5f, juce::Font::bold));
        g.drawText("VOCAL ARA", card.withTrimmedLeft(10.0f).withTrimmedTop(6.0f).withHeight(16.0f).toNearestInt(), juce::Justification::left);

        const int nCount = src ? static_cast<int>(src->detectedNotes.size()) : 0;
        g.setColour(isClassic ? juce::Colour(0xff5a606e) : juce::Colour(0xff8b92a1));
        g.setFont(juce::Font(10.0f, juce::Font::plain));
        g.drawText(juce::String(nCount) + juce::String::fromUTF8(" n\xe1\xbb\x91t \xc2\xb7 Melodic"),
                   card.withTrimmedLeft(10.0f).withTrimmedTop(22.0f).withHeight(14.0f).toNearestInt(), juce::Justification::left);
        g.setColour(isClassic ? juce::Colour(0xffc96226) : juce::Colour(0xffe67e32));
        g.setFont(juce::Font(9.5f, juce::Font::plain));
        g.drawText(juce::String(kNoteNames[params.keyRoot]) + " " + kScaleShort[static_cast<int>(params.scale)] + "  " + juce::String(static_cast<int>(std::round(hostBpm))) + " BPM",
                   card.withTrimmedLeft(10.0f).withTrimmedTop(35.0f).withHeight(13.0f).toNearestInt(), juce::Justification::left);

        // Quick Track Rail Controls: Auto Scale, "Tiếng khi nhấn nốt", and "Nốt gốc (xám)"
        {
            const auto rAuto = getRailAutoKeyRect();
            g.setColour(isClassic ? juce::Colour(0xffeceef2) : juce::Colour(0xff232730));
            g.fillRoundedRectangle(rAuto, 2.5f);
            g.setColour(isClassic ? juce::Colour(0xffc96226) : juce::Colour(0xffe67e32));
            g.drawRoundedRectangle(rAuto, 2.5f, 1.0f);
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText(juce::String::fromUTF8("Auto Scale (T\u1ef1 d\u00f2)"), rAuto.toNearestInt(), juce::Justification::centred);

            const auto rAud = getRailAuditionRect();
            g.setColour(noteAuditionEnabled
                ? (isClassic ? juce::Colour(0xfffdebd8) : juce::Colour(0xff382515))
                : (isClassic ? juce::Colour(0xffdcdee2) : juce::Colour(0xff20232a)));
            g.fillRoundedRectangle(rAud, 2.5f);
            g.setColour(noteAuditionEnabled
                ? juce::Colour(0xffd9772c)
                : (isClassic ? juce::Colour(0xffa4a9b3) : juce::Colour(0xff303542)));
            g.drawRoundedRectangle(rAud, 2.5f, 1.0f);
            g.setColour(noteAuditionEnabled
                ? (isClassic ? juce::Colour(0xffb54f12) : juce::Colour(0xfff5a05a))
                : (isClassic ? juce::Colour(0xff6b7280) : juce::Colour(0xff808898)));
            g.setFont(juce::Font(9.8f, juce::Font::plain));
            g.drawText(juce::String::fromUTF8("Ti\u1ebfng khi nh\u1ea5n n\u1ed1t"),
                       rAud.withTrimmedLeft(6.0f).withTrimmedRight(18.0f).toNearestInt(), juce::Justification::centredLeft);
            g.fillEllipse(rAud.getRight() - 12.0f, rAud.getCentreY() - 3.5f, 7.0f, 7.0f);

            const auto rOrig = getRailOriginalNotesRect();
            g.setColour(showOriginalNotes
                ? (isClassic ? juce::Colour(0xffffffff) : juce::Colour(0xff2a2f3a))
                : (isClassic ? juce::Colour(0xffdcdee2) : juce::Colour(0xff20232a)));
            g.fillRoundedRectangle(rOrig, 2.5f);
            g.setColour(showOriginalNotes
                ? (isClassic ? juce::Colour(0xff5b6069) : juce::Colour(0xff8e98ab))
                : (isClassic ? juce::Colour(0xffa4a9b3) : juce::Colour(0xff303542)));
            g.drawRoundedRectangle(rOrig, 2.5f, 1.0f);
            g.setColour(showOriginalNotes
                ? (isClassic ? juce::Colour(0xff1c1f24) : juce::Colour(0xffe6e8ec))
                : (isClassic ? juce::Colour(0xff6b7280) : juce::Colour(0xff808898)));
            g.setFont(juce::Font(9.8f, juce::Font::plain));
            g.drawText(juce::String::fromUTF8("N\u1ed1t g\u1ed1c (x\u00e1m)"),
                       rOrig.withTrimmedLeft(6.0f).withTrimmedRight(18.0f).toNearestInt(), juce::Justification::centredLeft);
            g.fillEllipse(rOrig.getRight() - 12.0f, rOrig.getCentreY() - 3.5f, 7.0f, 7.0f);
        }

        g.setColour(isClassic ? juce::Colour(0xff9fa4ae) : juce::Colour(0xff2a2e37));
        g.drawVerticalLine(static_cast<int>(railW) - 1, kMenuBarH + kToolbarH, H);
    }

    // 4. Top Timeline Ruler (32px, Bar.Beat + Seconds synced to Cubase BPM)
    g.setColour(isClassic ? juce::Colour(0xffd2d4d9) : juce::Colour(0xff1a1c21));
    g.fillRect(railW + kRulerW, kMenuBarH + kToolbarH, W - railW - kRulerW, kTimeRulerH);
    g.setColour(isClassic ? juce::Colour(0xff9fa4ae) : juce::Colour(0xff2a2e37));
    g.drawHorizontalLine(static_cast<int>(plot.getY()) - 1, railW, W);

    // Top-left 3-column ruler headers: [440] | [Key/Scale] | [Oct]
    g.setColour(isClassic ? juce::Colour(0xffd9dce1) : juce::Colour(0xff1b1e24));
    g.fillRect(railW, kMenuBarH + kToolbarH, kRulerW, kTimeRulerH);
    g.setColour(isClassic ? juce::Colour(0xff434853) : juce::Colour(0xff9aa1b0));
    g.setFont(juce::Font(9.5f, juce::Font::bold));
    g.drawText("440", static_cast<int>(railW), static_cast<int>(kMenuBarH + kToolbarH), static_cast<int>(kColTuneW), static_cast<int>(kTimeRulerH), juce::Justification::centred);
    g.drawText("Key/Scale", static_cast<int>(railW + kColTuneW), static_cast<int>(kMenuBarH + kToolbarH), static_cast<int>(kColKeyW), static_cast<int>(kTimeRulerH), juce::Justification::centred);
    g.drawText("Oct", static_cast<int>(railW + kColTuneW + kColKeyW), static_cast<int>(kMenuBarH + kToolbarH), static_cast<int>(kColClefW), static_cast<int>(kTimeRulerH), juce::Justification::centred);

    const double beatSec = 60.0 / std::max(40.0, hostBpm);
    const int firstBeat = std::max(0, static_cast<int>(std::floor(viewStartSec / beatSec)));
    const int lastBeat = static_cast<int>(std::ceil((viewStartSec + viewSpanSec) / beatSec)) + 1;
    const float pxPerSec = plot.getWidth() / static_cast<float>(std::max(0.25, viewSpanSec));

    {
        g.saveState();
        g.reduceClipRegion(static_cast<int>(plot.getX()), static_cast<int>(kMenuBarH + kToolbarH),
                             static_cast<int>(plot.getWidth()), static_cast<int>(kTimeRulerH));
        for (int bi = firstBeat; bi <= lastBeat; ++bi) {
            const double t = bi * beatSec;
            const float rx = timeToScreenX(t, plot);
            if (rx < plot.getX() - 2.0f || rx > plot.getRight() + 2.0f) continue;
            const bool isBar = (bi % 4 == 0);
            const int barNum = bi / 4 + 1;
            const int beatInBar = bi % 4 + 1;

            g.setColour(isClassic ? (isBar ? juce::Colour(0xff7f8490) : juce::Colour(0xffadb2bc))
                                  : (isBar ? juce::Colour(0xff565d6c) : juce::Colour(0xff2f3540)));
            g.drawVerticalLine(static_cast<int>(rx), isBar ? (kMenuBarH + kToolbarH) : (plot.getY() - 9.0f), plot.getY());

            if (isBar || pxPerSec >= 150.0f) {
                g.setColour(isClassic ? (isBar ? juce::Colour(0xff1f2329) : juce::Colour(0xff636a78))
                                      : (isBar ? juce::Colour(0xffe6e8ec) : juce::Colour(0xff737b8c)));
                g.setFont(juce::Font(10.5f, isBar ? juce::Font::bold : juce::Font::plain));
                g.drawText(isBar ? juce::String(barNum) : (juce::String(barNum) + "." + juce::String(beatInBar)),
                           static_cast<int>(rx) + 4, static_cast<int>(kMenuBarH + kToolbarH) + 2, 34, 14, juce::Justification::left);
            }
            if (isBar && pxPerSec >= 90.0f) {
                g.setColour(isClassic ? juce::Colour(0xff6e7584) : juce::Colour(0xff687080));
                g.setFont(juce::Font(9.0f, juce::Font::plain));
                g.drawText(juce::String(t, 1) + "s", static_cast<int>(rx) + 4, static_cast<int>(kMenuBarH + kToolbarH) + 16, 40, 13, juce::Justification::left);
            }
        }
        g.restoreState();
    }

    // 5. Left 3-Column Melodyne Studio Ruler + Semitone Lanes
    const int loInt = static_cast<int>(std::floor(viewMinMidi));
    const int hiInt = static_cast<int>(std::ceil(viewMaxMidi));
    const float laneH = plot.getHeight() / std::max(1.0f, viewMaxMidi - viewMinMidi);
    const bool isChromatic = (params.scale == toneblob::ScaleType::Chromatic);
    const juce::String shortScale = kScaleShort[static_cast<int>(params.scale)];

    g.setColour(isClassic ? juce::Colour(0xffcfd2d7) : juce::Colour(0xff181a1f));
    g.fillRect(railW, plot.getY(), kRulerW, plot.getHeight());

    // Plot lanes & ruler rows clipped neatly
    {
        g.saveState();
        g.reduceClipRegion(static_cast<int>(railW), static_cast<int>(plot.getY()),
                             static_cast<int>(kRulerW + plot.getWidth()), static_cast<int>(plot.getHeight()));

        for (int m = loInt; m <= hiInt; ++m) {
            const float yCenter = midiToScreenY(static_cast<float>(m), plot);
            const float yTop = yCenter - laneH * 0.5f;
            const int pc = ((m % 12) + 12) % 12;
            const bool isRoot = (!isChromatic && pc == params.keyRoot);
            const bool inScale = toneblob::OfflinePitchEngine::isMidiInScale(m, params.keyRoot, params.scale);
            const bool isBlack = kIsBlackKey[pc];

            // Canvas row fill
            juce::Colour laneFill;
            if (isClassic) {
                laneFill = !isChromatic
                    ? (isRoot ? juce::Colour(0xfff6f7f9) : inScale ? juce::Colour(0xfff2f3f5) : juce::Colour(0xffe1e3e7))
                    : (isBlack ? juce::Colour(0xffe2e4e8) : juce::Colour(0xfff3f4f6));
            } else {
                laneFill = !isChromatic
                    ? (isRoot ? juce::Colour(0xff20242c) : inScale ? juce::Colour(0xff1a1d24) : juce::Colour(0xff13151a))
                    : (isBlack ? juce::Colour(0xff131519) : juce::Colour(0xff181b21));
            }
            g.setColour(adjustBgColour(laneFill, isClassic));
            g.fillRect(plot.getX(), yTop, plot.getWidth(), laneH);

            // Crisp horizontal line
            const float hBaseA = isClassic
                ? (isRoot ? 0.22f : pc == 0 ? 0.14f : 0.08f)
                : (isRoot ? 0.16f : pc == 0 ? 0.10f : 0.045f);
            g.setColour((isClassic ? juce::Colours::black : juce::Colours::white).withAlpha(adjustGridAlpha(hBaseA)));
            g.drawHorizontalLine(static_cast<int>(yTop), plot.getX(), plot.getRight());

            // Col 1: 440 tuning mini bar
            g.setColour(isClassic ? juce::Colour(0xffe4e6ea) : juce::Colour(0xff17191e));
            g.fillRect(railW, yTop, kColTuneW, laneH);
            if (laneH >= 10.0f) {
                const float barW = isRoot ? 14.0f : 11.0f;
                const float barH = std::clamp(laneH * 0.14f, 2.0f, 3.0f);
                const float bx = railW + (kColTuneW - barW) * 0.5f;
                g.setColour(isClassic ? (isRoot ? juce::Colours::white : juce::Colour(0xfff2f3f5)) : juce::Colour(0xff232730));
                g.fillRect(bx, yCenter - barH * 0.5f, barW, barH);
                g.setColour(isClassic ? (isRoot ? juce::Colour(0xff2e3239) : juce::Colour(0xff8d929d))
                                      : (isRoot ? juce::Colour(0xffe67e32) : juce::Colour(0xff4d5463)));
                g.drawRect(bx, yCenter - barH * 0.5f, barW, barH, isRoot ? 1.2f : 0.8f);
                if (isRoot) {
                    g.setColour(isClassic ? juce::Colour(0xffe4e6ea) : juce::Colour(0xff17191e));
                    g.fillEllipse(railW + kColTuneW * 0.5f + 1.5f, yCenter - 2.2f, 4.4f, 4.4f);
                    g.setColour(isClassic ? juce::Colour(0xff2e3239) : juce::Colour(0xffe67e32));
                    g.drawEllipse(railW + kColTuneW * 0.5f + 1.5f, yCenter - 2.2f, 4.4f, 4.4f, 1.0f);
                }
            }

            // Col 2: Key/Scale boxed row
            const float c2x = railW + kColTuneW;
            g.setColour(isClassic ? juce::Colour(0xffd2d5da) : juce::Colour(0xff14161a));
            g.fillRect(c2x, yTop, kColKeyW, laneH);
            const float padY = laneH >= 16.0f ? 1.5f : 0.7f;
            const juce::Rectangle<float> box(c2x + 3.0f, yTop + padY, kColKeyW - 6.0f, std::max(5.0f, laneH - padY * 2.0f));
            g.setColour(isRoot
                ? (isClassic ? juce::Colour(0xfff9fafb) : juce::Colour(0xff2a2e38))
                : ((!isChromatic ? inScale : !isBlack)
                    ? (isClassic ? juce::Colour(0xffeaecf0) : juce::Colour(0xff1f232b))
                    : (isClassic ? juce::Colour(0xffd6d9df) : juce::Colour(0xff16181e))));
            g.fillRect(box);
            g.setColour(isRoot
                ? (isClassic ? juce::Colour(0xff262930) : juce::Colour(0xffe67e32))
                : (isClassic ? juce::Colour(0xffa9aeb8) : juce::Colour(0xff2c313c)));
            g.drawRect(box, isRoot ? 1.1f : 0.7f);

            if (laneH >= 7.0f) {
                const juce::String rowLabel = isRoot ? (juce::String(kNoteNames[pc]) + " " + shortScale) : juce::String(kNoteNames[pc]);
                g.setColour(isRoot
                    ? (isClassic ? juce::Colour(0xff121418) : juce::Colours::white)
                    : (inScale
                        ? (isClassic ? juce::Colour(0xff3d424d) : juce::Colour(0xffb4bac6))
                        : (isClassic ? juce::Colour(0xff6b717d) : juce::Colour(0xff5c6372))));
                g.setFont(juce::Font(std::clamp(laneH * 0.66f, 6.8f, 10.5f), isRoot ? juce::Font::bold : juce::Font::plain));
                const float trimR = (laneH >= 11.5f) ? 11.0f : 2.0f;
                g.drawText(rowLabel, box.withTrimmedRight(trimR).toNearestInt(), juce::Justification::centred);

                if (laneH >= 11.5f) {
                    // Subtle up/down stepper arrows matching PitchCanvas.tsx
                    const float ax = box.getRight() - 6.5f;
                    juce::Path tri;
                    tri.addTriangle(ax, yCenter - 3.3f, ax - 2.1f, yCenter - 0.8f, ax + 2.1f, yCenter - 0.8f);
                    tri.addTriangle(ax, yCenter + 3.3f, ax - 2.1f, yCenter + 0.8f, ax + 2.1f, yCenter + 0.8f);
                    g.setColour(isClassic ? (isRoot ? juce::Colour(0xff585e6a) : juce::Colour(0xff969ba6)) : juce::Colour(0xff5d6473));
                    g.fillPath(tri);
                }
            }

            // Col 3: Octave number column
            const float c3x = railW + kColTuneW + kColKeyW;
            g.setColour(isClassic ? (isRoot ? juce::Colour(0xfff1f2f5) : juce::Colour(0xffe6e8ec))
                                  : (isRoot ? juce::Colour(0xff1d2027) : juce::Colour(0xff16181d)));
            g.fillRect(c3x, yTop, kColClefW, laneH);
            if ((isRoot || (isChromatic && pc == 0)) && laneH >= 7.0f) {
                g.setColour(isClassic ? juce::Colour(0xff2c3038) : juce::Colour(0xffd2d7e2));
                g.setFont(juce::Font(std::clamp(laneH * 0.68f, 7.2f, 10.0f), juce::Font::bold));
                g.drawText(juce::String(m / 12 - 1), static_cast<int>(c3x), static_cast<int>(yTop),
                           static_cast<int>(kColClefW), static_cast<int>(std::max(8.0f, laneH)), juce::Justification::centred);
            }
            g.setColour(isClassic ? juce::Colour(0xffbec2cb) : juce::Colour(0xff262a33));
            g.drawHorizontalLine(static_cast<int>(yTop), railW, railW + kColTuneW);
            g.drawHorizontalLine(static_cast<int>(yTop), c3x, railW + kRulerW);
        }
        g.restoreState();
    }

    // Ruler column dividers
    g.setColour(isClassic ? juce::Colour(0xff9fa4ae) : juce::Colour(0xff2f3440));
    g.drawVerticalLine(static_cast<int>(railW + kColTuneW), kMenuBarH + kToolbarH, plot.getBottom());
    g.drawVerticalLine(static_cast<int>(railW + kColTuneW + kColKeyW), kMenuBarH + kToolbarH, plot.getBottom());
    g.drawVerticalLine(static_cast<int>(plot.getX()) - 1, kMenuBarH + kToolbarH, plot.getBottom());

    // 6. Plot Contents (clipped cleanly)
    g.saveState();
    g.reduceClipRegion(plot.toNearestInt());

    // Vertical BPM bar/beat grid lines
    for (int bi = firstBeat; bi <= lastBeat; ++bi) {
        const float tx = timeToScreenX(bi * beatSec, plot);
        if (tx < plot.getX() || tx > plot.getRight()) continue;
        const bool isBar = (bi % 4 == 0);
        const float vBaseA = isClassic ? (isBar ? 0.18f : 0.086f) : (isBar ? 0.14f : 0.067f);
        g.setColour((isClassic ? juce::Colours::black : juce::Colours::white).withAlpha(adjustGridAlpha(vBaseA)));
        g.drawVerticalLine(static_cast<int>(tx), plot.getY(), plot.getBottom());
    }

    if (src == nullptr) {
        g.setColour(isClassic ? juce::Colour(0xff525866) : juce::Colour(0xff8b92a1));
        g.setFont(juce::Font(13.0f, juce::Font::plain));
        g.drawText(juce::String::fromUTF8("Ch\xe1\xbb\x8dn Audio Event vocal trong Cubase \xe2\x86\x92 Audio \xe2\x86\x92 Extensions \xe2\x86\x92 MeLuadyne"),
                   plot.toNearestInt(), juce::Justification::centred);
    } else if (src->isAnalyzing) {
        g.setColour(isClassic ? juce::Colour(0xff525866) : juce::Colour(0xff8b92a1));
        g.setFont(juce::Font(13.0f, juce::Font::plain));
        g.drawText(juce::String::fromUTF8("\xc4\x90" "ang ph\xc3\xa2n t\xc3\xad" "ch cao \xc4\x91\xe1\xbb\x99 vocal..."),
                   plot.toNearestInt(), juce::Justification::centred);
    } else if (!src->detectedNotes.empty()) {
        const auto& notes = src->detectedNotes;
        const float maxHalfH = std::max(6.0f, laneH * 1.18f * blobScale);

        // Determine flat vertical seams between adjacent notes (< 0.08s gap)
        std::vector<bool> flatL(notes.size(), false);
        std::vector<bool> flatR(notes.size(), false);
        for (size_t i = 0; i + 1 < notes.size(); ++i) {
            const double gapSec = static_cast<double>(notes[i + 1].startSample - notes[i].endSample) / sr;
            if (gapSec < 0.08) { flatR[i] = true; flatL[i + 1] = true; }
        }

        // 6. Melodyne Gray Metallic Target Boxes (Pitch & Split tools) & Vertical Cut Lines
        if (showOriginalNotes && (activeTool == ToolMode::Pitch || activeTool == ToolMode::Split)) {
            const float boxH = std::max(10.0f, laneH);
            const float cutExt = std::max(9.0f, laneH * 0.52f);
            for (size_t i = 0; i < notes.size(); ++i) {
                const auto& b = notes[i];
                const float x1 = timeToScreenX(static_cast<double>(b.startSample) / sr, plot);
                const float x2 = timeToScreenX(static_cast<double>(b.endSample) / sr, plot);
                const float bw = std::max(10.0f, x2 - x1);
                if (x1 + bw < plot.getX() - 12.0f || x1 > plot.getRight() + 12.0f) continue;

                const bool isSel = selectedNoteIndices.count(static_cast<int>(i)) > 0;
                const float snappedRow = std::round(b.targetMidi);
                const float rowCenter = midiToScreenY(snappedRow, plot);
                const float boxTop = rowCenter - boxH * 0.5f;
                const juce::Rectangle<float> boxRect(x1, boxTop, bw, boxH);

                // Soft silver-gray metallic vertical gradient matching Melodyne screenshot
                if (isClassic) {
                    juce::ColourGradient bg(
                        isSel ? juce::Colour(0xffc9cdd5) : juce::Colour(0xffd2d5dc), x1, boxTop,
                        isSel ? juce::Colour(0xffdfe2e8) : juce::Colour(0xffeceef2), x1, boxTop + boxH, false);
                    bg.addColour(0.55, isSel ? juce::Colour(0xffeaecf0) : juce::Colour(0xfff5f6f8));
                    g.setGradientFill(bg);
                } else {
                    juce::ColourGradient bg(
                        isSel ? juce::Colour(0xff343a47) : juce::Colour(0xff272c36), x1, boxTop,
                        isSel ? juce::Colour(0xff232732) : juce::Colour(0xff1b1f27), x1, boxTop + boxH, false);
                    g.setGradientFill(bg);
                }
                g.fillRect(boxRect);

                // Crisp 1px border around gray note box
                g.setColour(isClassic
                    ? (isSel ? juce::Colour(0xff2f343d) : juce::Colour(0xff5b6069))
                    : (isSel ? juce::Colour(0xff8e98ab) : juce::Colour(0xff4a5160)));
                g.drawRect(boxRect, isSel ? 1.15f : 0.85f);

                // Vertical thin dark-gray cut/separation lines extending ABOVE & BELOW semitone box
                const bool showLeftCut = (activeTool == ToolMode::Split) || flatL[i];
                const bool showRightCut = (activeTool == ToolMode::Split) || flatR[i];
                g.setColour(isClassic ? juce::Colour(0xff5a5f68) : juce::Colour(0xff8f97a8));
                if (showLeftCut) {
                    g.drawLine(x1, boxTop - cutExt, x1, boxTop + boxH + cutExt, 1.0f);
                }
                if (showRightCut) {
                    g.drawLine(x1 + bw, boxTop - cutExt, x1 + bw, boxTop + boxH + cutExt, 1.0f);
                }
            }
        }

        // 6A. Organic Melodyne Thermal Blobs
        for (size_t i = 0; i < notes.size(); ++i) {
            const auto& b = notes[i];
            const float x1 = timeToScreenX(static_cast<double>(b.startSample) / sr, plot);
            const float x2 = timeToScreenX(static_cast<double>(b.endSample) / sr, plot);
            const float bw = std::max(10.0f, x2 - x1);
            if (x1 + bw < plot.getX() - 10.0f || x1 > plot.getRight() + 10.0f) continue;

            const float cy = midiToScreenY(b.targetMidi, plot);
            const float gainScale = std::clamp(std::pow(10.0f, b.gainDb / 20.0f), 0.35f, 1.48f);
            const bool isSel = selectedNoteIndices.count(static_cast<int>(i)) > 0;
            const bool isHov = (hoveredNoteIndex == static_cast<int>(i));
            const bool isOut = !isChromatic && !b.isSibilant && !isBypassed
                && !toneblob::OfflinePitchEngine::isMidiInScale(static_cast<int>(std::round(b.targetMidi)), params.keyRoot, params.scale);

            // Unclipped Melodyne-style ghost original blob outline when dragged vertically off origMidi
            if (showOriginalNotes && !isBypassed && !b.isSibilant && std::abs(b.targetMidi - b.origMidi) > 0.08f) {
                const float origCy = midiToScreenY(b.origMidi, plot);
                juce::Path ghostBlob;
                drawOrganicBlobPath(ghostBlob, x1, bw, origCy, maxHalfH, b.envPeaks, gainScale, flatL[i], flatR[i]);
                g.setColour(isClassic ? juce::Colour(0xb8480a0e) : juce::Colour(0x5cffd2b4));
                g.strokePath(ghostBlob, juce::PathStrokeType(1.1f));
            }

            juce::Path blob;
            drawOrganicBlobPath(blob, x1, bw, cy, maxHalfH, b.envPeaks, gainScale, flatL[i], flatR[i]);

            // Subtle Melodyne drop shadow on classic light canvas
            if (isClassic) {
                g.setColour(isOut
                    ? (isSel ? juce::Colour(0x40192d82) : juce::Colour(0x281e40af))
                    : (isSel ? juce::Colour(0x3a500a28) : juce::Colour(0x243c0f19)));
                g.fillPath(blob, juce::AffineTransform::translation(0.0f, isSel ? 2.5f : 1.8f));
            }

            // Exact 9-stop thermal gradient from PitchCanvas.tsx (no duplicate stops at 0/1!)
            juce::Colour edgeCol, c20, c38, c50;
            bool isNineStop = false;
            juce::Colour c47, c48;
            if (isBypassed) {
                edgeCol = juce::Colour(0x458a919e);
                c50 = juce::Colour(0x66c3c8d2);
            } else if (b.isSibilant) {
                edgeCol = juce::Colour(0xb0808694);
                c50 = juce::Colour(0xc8dadee6);
            } else if (isOut && isSel) {
                edgeCol = adjustNoteColour(juce::Colour(0xff1e1b5e));
                c20 = adjustNoteColour(juce::Colour(0xff3137a8));
                c38 = adjustNoteColour(juce::Colour(0xff2d76d8));
                c50 = adjustNoteColour(juce::Colour(0xff72d5ff));
            } else if (isOut) {
                isNineStop = true;
                edgeCol = adjustNoteColour(juce::Colour(0xff2a2f78));
                c20 = adjustNoteColour(juce::Colour(0xff3c5ec2));
                c38 = adjustNoteColour(juce::Colour(0xff53a2eb));
                c48 = adjustNoteColour(juce::Colour(0xffc7efff));
                c50 = adjustNoteColour(juce::Colour(0xffe8f9ff));
            } else if (isSel) {
                edgeCol = adjustNoteColour(juce::Colour(0xff72084d));
                c20 = adjustNoteColour(juce::Colour(0xffb4125f));
                c38 = adjustNoteColour(juce::Colour(0xffdf4840));
                c50 = adjustNoteColour(juce::Colour(0xfff06f3e));
            } else {
                isNineStop = true;
                edgeCol = adjustNoteColour(juce::Colour(0xff8f135c));
                c20 = adjustNoteColour(juce::Colour(0xffcc2a5c));
                c38 = adjustNoteColour(juce::Colour(0xffee783d));
                c47 = adjustNoteColour(juce::Colour(0xffffe896));
                c50 = adjustNoteColour(juce::Colour(0xfffffadf));
            }
            juce::ColourGradient grad(edgeCol, x1, cy - maxHalfH,
                                      edgeCol, x1, cy + maxHalfH, false);
            if (isBypassed || b.isSibilant) {
                grad.addColour(0.50, c50);
            } else if (isNineStop) {
                grad.addColour(0.20, c20);
                grad.addColour(0.37, c38);
                grad.addColour(0.47, isOut ? c48 : c47);
                grad.addColour(0.50, c50);
                grad.addColour(0.53, isOut ? c48 : c47);
                grad.addColour(0.63, c38);
                grad.addColour(0.80, c20);
            } else {
                grad.addColour(0.19, c20);
                grad.addColour(0.38, c38);
                grad.addColour(0.50, c50);
                grad.addColour(0.62, c38);
                grad.addColour(0.81, c20);
            }
            g.setGradientFill(grad);
            g.fillPath(blob);

            // Interior clipped details (hover highlight, formant dashed bar, sibilance hatching, attack wedge, fade)
            {
                g.saveState();
                g.reduceClipRegion(blob);
                if (isHov && !isSel) {
                    g.setColour(juce::Colour(0x16ffffff));
                    g.fillRect(x1, cy - maxHalfH, bw, maxHalfH * 2.0f);
                }
                if (std::abs(b.formantShift) >= 0.08f) {
                    const float fy = cy - std::clamp(b.formantShift / 12.0f, -1.0f, 1.0f) * (maxHalfH * 0.65f);
                    g.setColour(juce::Colour(0xebfff082));
                    const float dash[2] = { 5.0f, 3.0f };
                    g.drawDashedLine(juce::Line<float>(x1 + 2.0f, fy, x1 + bw - 2.0f, fy), dash, 2, 1.8f);
                }
                if (b.isSibilant || activeTool == ToolMode::Sibilant) {
                    g.setColour(b.isSibilant
                        ? (isClassic ? juce::Colour(0x6b373e4a) : juce::Colour(0x58dce2ec))
                        : juce::Colour(0x24ffffff));
                    for (float hx = x1 - maxHalfH; hx < x1 + bw + maxHalfH; hx += 6.0f) {
                        g.drawLine(hx, cy + maxHalfH, hx + maxHalfH * 1.4f, cy - maxHalfH, 1.0f);
                    }
                }
                if (activeTool == ToolMode::Attack || std::abs(b.attackPct - 100.0f) >= 8.0f) {
                    const float atkW = std::clamp((200.0f - b.attackPct) / 200.0f, 0.08f, 0.45f) * std::min(44.0f, bw * 0.65f);
                    juce::Path wedge;
                    wedge.addTriangle(x1, cy - maxHalfH * 0.55f, x1 + atkW, cy, x1, cy + maxHalfH * 0.55f);
                    g.setColour(isClassic ? juce::Colour(0x9effffff) : juce::Colour(0x73ffebaa));
                    g.fillPath(wedge);
                }
                if (activeTool == ToolMode::Fade || b.transitionMs > 30.0f) {
                    const float fw = std::min(bw * 0.35f, (b.transitionMs / 1000.0f) * pxPerSec);
                    g.setColour(isClassic ? juce::Colour(0x45ffffff) : juce::Colour(0x45000000));
                    g.fillRect(x1, cy - maxHalfH, fw, maxHalfH * 2.0f);
                    g.fillRect(x1 + bw - fw, cy - maxHalfH, fw, maxHalfH * 2.0f);
                }
                g.restoreState();
            }

            // Crisp outline
            juce::Colour outlineCol;
            if (isOut) outlineCol = isSel ? juce::Colour(0xff0f172a) : (isClassic ? juce::Colour(0xb81e3a8a) : juce::Colour(0xad7dd3fc));
            else outlineCol = isSel ? juce::Colour(0xff3b0711) : (isClassic ? juce::Colour(0x6b6e0c3a) : juce::Colour(0x61ffbe82));
            g.setColour(outlineCol);
            g.strokePath(blob, juce::PathStrokeType(isSel ? 1.55f : isOut ? 1.15f : 0.85f));

            if (flatL[i]) {
                g.setColour(isOut ? juce::Colour(0xff1e3a8a) : (isSel ? juce::Colour(0xff2e050c) : juce::Colour(0xa6780e34)));
                g.drawLine(x1, cy - maxHalfH * 0.52f, x1, cy + maxHalfH * 0.52f, 1.35f);
            }
        }

        // 6B. Sleek Glowing Golden Transition Arcs (Pitch tool ONLY!)
        if (activeTool == ToolMode::Pitch) {
            for (size_t i = 0; i + 1 < notes.size(); ++i) {
                const auto& a = notes[i];
                const auto& b = notes[i + 1];
                if (static_cast<double>(b.startSample - a.endSample) / sr > 0.28) continue;
                float ax, ay, bx, by, c1x, c2x;
                getTransitionArcGeometry(a, b, sr, plot, ax, ay, bx, by, c1x, c2x);
                if (std::max(ax, bx) < plot.getX() - 12.0f || std::min(ax, bx) > plot.getRight() + 12.0f) continue;

                const bool isTransHov = (hoveredTransitionIndex == static_cast<int>(i + 1));
                juce::Path arc;
                arc.startNewSubPath(ax, ay);
                arc.cubicTo(c1x, ay, c2x, by, bx, by);

                g.setColour(isBypassed ? juce::Colour(0x5578a5dc)
                                       : isTransHov ? juce::Colour(0xebffc832) : juce::Colour(0x52ffb030));
                g.strokePath(arc, juce::PathStrokeType(isTransHov ? 5.8f : 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour(isBypassed ? juce::Colour(0xff8ec0f0)
                                       : isTransHov ? juce::Colour(0xfffff9c4) : juce::Colour(0xdcffdf55));
                g.strokePath(arc, juce::PathStrokeType(isTransHov ? 2.1f : 1.15f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

                const float dr = isTransHov ? 4.0f : 2.2f;
                g.setColour(isBypassed ? juce::Colour(0x8c8ec0f0)
                                       : isTransHov ? juce::Colour(0xfffff3a1) : juce::Colour(0x6effd24b));
                g.fillEllipse(ax - dr, ay - dr, dr * 2.0f, dr * 2.0f);
                g.fillEllipse(bx - dr, by - dr, dr * 2.0f, dr * 2.0f);
                if (isTransHov) {
                    g.setColour(juce::Colour(0xff6b3a00));
                    g.drawEllipse(ax - dr, ay - dr, dr * 2.0f, dr * 2.0f, 1.0f);
                    g.drawEllipse(bx - dr, by - dr, dr * 2.0f, dr * 2.0f, 1.0f);
                }
            }
        }

        // 6C. ONE Continuous Dark-Crimson Pitch Curve WITH Crisp White Halo (UNCLIPPED so scoops/overshoots escape the blob!)
        {
            // Optional faint unclipped original pitch curve when drift/modulation/customCurve is edited
            for (size_t i = 0; i < notes.size(); ++i) {
                if (isBypassed) continue;
                const auto& b = notes[i];
                const bool isDraftNote = (static_cast<int>(i) == draftCurveNoteIndex);
                const bool hasCurveEdit = isDraftNote || (b.customCurve.size() >= 2);
                const bool hasDriftModEdit = (selectedNoteIndices.count(static_cast<int>(i)) > 0)
                    && (std::abs(b.driftPct - 100.0f) + std::abs(b.modulationPct - 100.0f) > 2.0f);
                if (!hasCurveEdit && !hasDriftModEdit) continue;
                const float x1 = timeToScreenX(static_cast<double>(b.startSample) / sr, plot);
                const float x2 = timeToScreenX(static_cast<double>(b.endSample) / sr, plot);
                const float bw = std::max(10.0f, x2 - x1);
                if (x1 + bw < plot.getX() - 40.0f || x1 > plot.getRight() + 40.0f) continue;
                const int refSteps = std::clamp(std::max(static_cast<int>(b.contour.size() * 2), static_cast<int>(bw / 1.5f)), 24, 320);
                juce::Path refPath;
                auto origCopy = b;
                origCopy.driftPct = 100.0f;
                origCopy.modulationPct = 100.0f;
                origCopy.vibEnabled = false;
                origCopy.customCurve.clear();
                for (int s = 0; s <= refSteps; ++s) {
                    const float t = static_cast<float>(s) / static_cast<float>(refSteps);
                    const float px = x1 + t * bw;
                    const float py = midiToScreenY(toneblob::OfflinePitchEngine::evaluateDisplayedMidi(origCopy, t, sr, nullptr, nullptr), plot);
                    if (s == 0) refPath.startNewSubPath(px, py);
                    else refPath.lineTo(px, py);
                }
                g.setColour(isClassic ? juce::Colour(0x6b3e080c) : juce::Colour(0x4cffdcc3));
                g.strokePath(refPath, juce::PathStrokeType(1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }

            juce::Path pitchCurve;
            bool started = false;
            for (size_t i = 0; i < notes.size(); ++i) {
                const auto& b = notes[i];
                const float x1 = timeToScreenX(static_cast<double>(b.startSample) / sr, plot);
                const float x2 = timeToScreenX(static_cast<double>(b.endSample) / sr, plot);
                const float bw = std::max(10.0f, x2 - x1);
                if (x1 + bw < plot.getX() - 40.0f || x1 > plot.getRight() + 40.0f) { started = false; continue; }

                const auto* prev = i > 0 ? &notes[i - 1] : nullptr;
                const auto* next = i + 1 < notes.size() ? &notes[i + 1] : nullptr;
                const double prevGap = prev ? static_cast<double>(b.startSample - prev->endSample) / sr : 99.0;
                const bool connected = prev != nullptr && prevGap >= -0.02 && prevGap <= 0.16
                    && std::abs(b.targetMidi - prev->targetMidi) <= 14.0f;
                const int steps = std::clamp(std::max(static_cast<int>(b.contour.size() * 2), static_cast<int>(bw / 1.4f)), 24, 360);

                for (int s = 0; s <= steps; ++s) {
                    const float t = static_cast<float>(s) / static_cast<float>(steps);
                    const float px = x1 + t * bw;
                    float dispMidi;
                    if (isBypassed) {
                        auto origCopy = b;
                        origCopy.targetMidi = b.origMidi;
                        origCopy.driftPct = 100.0f;
                        origCopy.modulationPct = 100.0f;
                        origCopy.transitionSmoothPct = 0.0f;
                        origCopy.vibEnabled = false;
                        origCopy.customCurve.clear();
                        dispMidi = toneblob::OfflinePitchEngine::evaluateDisplayedMidi(origCopy, t, sr, prev, next);
                    } else {
                        dispMidi = toneblob::OfflinePitchEngine::evaluateDisplayedMidi(b, t, sr, prev, next);
                    }
                    const float py = midiToScreenY(dispMidi, plot);
                    if (!started || (s == 0 && !connected)) {
                        pitchCurve.startNewSubPath(px, py);
                        started = true;
                    } else {
                        pitchCurve.lineTo(px, py);
                    }
                }
            }
            if (!pitchCurve.isEmpty()) {
                g.setColour(isClassic ? juce::Colour(0xe6ffffff) : juce::Colour(0x7affe8c8));
                g.strokePath(pitchCurve, juce::PathStrokeType(isClassic ? 3.2f : 3.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour(isBypassed ? juce::Colour(0xff2f65a3)
                    : adjustNoteColour(isClassic ? juce::Colour(0xff8c1804) : juce::Colour(0xffd63315)));
                g.strokePath(pitchCurve, juce::PathStrokeType(isClassic ? 1.65f : 1.75f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        }

        // 6D. Vovious-style White Custom Curve & Hollow Circle Nodes (○)
        for (size_t i = 0; i < notes.size(); ++i) {
            const auto& b = notes[i];
            const bool isDraftNote = (static_cast<int>(i) == draftCurveNoteIndex);
            const auto& curvePts = isDraftNote ? draftCurveNodes : b.customCurve;
            if (curvePts.size() < 2) continue;
            const float x1 = timeToScreenX(static_cast<double>(b.startSample) / sr, plot);
            const float x2 = timeToScreenX(static_cast<double>(b.endSample) / sr, plot);
            const float bw = std::max(10.0f, x2 - x1);
            const float tFirst = curvePts.front().t;
            const float tLast = curvePts.back().t;
            const float spanPx = std::max(12.0f, (tLast - tFirst) * bw);
            const int curveSteps = std::clamp(static_cast<int>(spanPx / 2.2f), 20, 260);
            juce::Path wp;
            for (int s = 0; s <= curveSteps; ++s) {
                const float u = static_cast<float>(s) / static_cast<float>(curveSteps);
                const float tn = tFirst + u * (tLast - tFirst);
                bool hit = false;
                const float off = toneblob::OfflinePitchEngine::evaluateCustomCurve(curvePts, tn, hit);
                const float px = x1 + tn * bw;
                const float py = midiToScreenY(b.targetMidi + (hit ? off : curvePts.front().offset), plot);
                if (s == 0) wp.startNewSubPath(px, py); else wp.lineTo(px, py);
            }
            g.setColour(isClassic ? juce::Colour(0x8c1c0c18) : juce::Colour(0x8c000000));
            g.strokePath(wp, juce::PathStrokeType(4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour(juce::Colours::white);
            g.strokePath(wp, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            if (isDraftNote || activeTool == ToolMode::Draw || selectedNoteIndices.count(static_cast<int>(i)) > 0) {
                for (size_t k = 0; k < curvePts.size(); ++k) {
                    const auto& nd = curvePts[k];
                    const float px = x1 + nd.t * bw;
                    const float py = midiToScreenY(b.targetMidi + nd.offset, plot);
                    const bool isHov = (isDraftNote && (static_cast<int>(k) == hoveredCurveNodeIndex || static_cast<int>(k) == dragCurveNodeIndex));
                    const float rad = isHov ? 6.5f : 5.4f;
                    g.setColour(isHov ? juce::Colour(0x8ce67e32) : juce::Colour(0x5c1e0a19));
                    g.fillEllipse(px - rad, py - rad, rad * 2.0f, rad * 2.0f);
                    g.setColour(isHov ? juce::Colour(0xffffd166) : juce::Colours::white);
                    g.drawEllipse(px - rad, py - rad, rad * 2.0f, rad * 2.0f, isHov ? 2.2f : 1.75f);
                }
                if (activeTool == ToolMode::Draw && hoveredCurveInsertNote == static_cast<int>(i) && hoveredCurveNodeIndex < 0) {
                    const float gx = x1 + hoveredCurveInsertT * bw;
                    const float gy = midiToScreenY(b.targetMidi + hoveredCurveInsertOff, plot);
                    g.setColour(juce::Colour(0x52ffd166));
                    g.fillEllipse(gx - 4.6f, gy - 4.6f, 9.2f, 9.2f);
                    g.setColour(juce::Colour(0xffffd166));
                    g.drawEllipse(gx - 4.6f, gy - 4.6f, 9.2f, 9.2f, 1.5f);
                }
            }
        }

        // Live freehand Brush Draw stroke preview (works inside OR outside notes & across multiple notes!)
        if (dragKind == DragKind::DrawCurve && drawStrokeWorld.size() >= 2) {
            juce::Path wp;
            for (size_t k = 0; k < drawStrokeWorld.size(); ++k) {
                const float px = timeToScreenX(drawStrokeWorld[k].timeSec, plot);
                const float py = midiToScreenY(drawStrokeWorld[k].midi, plot);
                if (k == 0) wp.startNewSubPath(px, py); else wp.lineTo(px, py);
            }
            g.setColour(juce::Colour(0x80000000));
            g.strokePath(wp, juce::PathStrokeType(4.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour(juce::Colours::white);
            g.strokePath(wp, juce::PathStrokeType(2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Floating Vovious [ ✕ | ✓ ] confirm / cancel pill bar above draft curve
        if (draftCurveNoteIndex >= 0 && static_cast<size_t>(draftCurveNoteIndex) < notes.size()) {
            const auto bar = getDraftBarBounds(notes[static_cast<size_t>(draftCurveNoteIndex)], sr, plot);
            const juce::Rectangle<float> btnX(bar.getX(), bar.getY(), bar.getWidth() * 0.5f, bar.getHeight());
            const juce::Rectangle<float> btnOk(bar.getX() + bar.getWidth() * 0.5f, bar.getY(), bar.getWidth() * 0.5f, bar.getHeight());

            g.setColour(juce::Colour(0x55000000));
            g.fillRoundedRectangle(bar.translated(0.0f, 2.0f), 5.0f);
            g.setColour(juce::Colour(0xff3a3c42));
            g.fillRoundedRectangle(bar, 5.0f);

            if (hoveredDraftBtn == 1) {
                g.setColour(juce::Colour(0xffb91c1c));
                g.fillRoundedRectangle(btnX.reduced(1.5f), 3.5f);
            } else if (hoveredDraftBtn == 2) {
                g.setColour(juce::Colour(0xff1f9d55));
                g.fillRoundedRectangle(btnOk.reduced(1.5f), 3.5f);
            }

            g.setColour(juce::Colour(0xff23252c));
            g.drawRoundedRectangle(bar, 5.0f, 1.0f);
            g.drawVerticalLine(static_cast<int>(bar.getCentreX()), bar.getY() + 3.0f, bar.getBottom() - 3.0f);

            // Crisp vector ✕
            g.setColour(juce::Colours::white);
            const float xcx = btnX.getCentreX(), xcy = btnX.getCentreY();
            g.drawLine(xcx - 4.0f, xcy - 4.0f, xcx + 4.0f, xcy + 4.0f, 1.9f);
            g.drawLine(xcx + 4.0f, xcy - 4.0f, xcx - 4.0f, xcy + 4.0f, 1.9f);

            // Crisp vector ✓
            juce::Path chk;
            const float ocx = btnOk.getCentreX(), ocy = btnOk.getCentreY();
            chk.startNewSubPath(ocx - 4.5f, ocy + 0.3f);
            chk.lineTo(ocx - 1.2f, ocy + 3.8f);
            chk.lineTo(ocx + 4.8f, ocy - 3.6f);
            g.strokePath(chk, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Split (Cut) tool crisp vertical cut guide line OR Merge ("Gộp") highlight on existing adjacent seam
        if (activeTool == ToolMode::Split && hoverMergeLeftIdx >= 0) {
            const float bandTop = std::max(plot.getY() + 4.0f, hoverMergeYMid - std::max(24.0f, laneH * 1.35f));
            const float bandBot = std::min(plot.getBottom() - 4.0f, hoverMergeYMid + std::max(24.0f, laneH * 1.35f));
            g.setColour(juce::Colour(0x3810b981));
            g.fillRect(hoverMergeX - 9.0f, bandTop, 18.0f, bandBot - bandTop);
            g.setColour(juce::Colour(0xff10b981));
            g.drawLine(hoverMergeX, bandTop, hoverMergeX, bandBot, 2.0f);
            const juce::Rectangle<float> badge(hoverMergeX - 18.0f, std::max(plot.getY() + 4.0f, bandTop - 20.0f), 36.0f, 18.0f);
            g.setColour(juce::Colour(0xff059669));
            g.fillRoundedRectangle(badge, 3.0f);
            g.setColour(juce::Colours::white);
            g.setFont(juce::Font(10.0f, juce::Font::bold));
            g.drawText(juce::String::fromUTF8("G\u1ed9p"), badge.toNearestInt(), juce::Justification::centred);
        } else if (activeTool == ToolMode::Split && hoverSplitNote >= 0 && static_cast<size_t>(hoverSplitNote) < notes.size()) {
            const float rowCenter = midiToScreenY(std::round(notes[static_cast<size_t>(hoverSplitNote)].targetMidi), plot);
            const float cutExt = std::max(11.0f, laneH * 0.62f);
            const float yTopCut = rowCenter - laneH * 0.5f - cutExt;
            const float yBotCut = rowCenter + laneH * 0.5f + cutExt;
            g.setColour(isClassic ? juce::Colour(0xff1e2228) : juce::Colours::white);
            g.drawLine(hoverSplitX, yTopCut, hoverSplitX, yBotCut, 1.4f);

            // Tiny crisp cut triangles at top & bottom (authentic Melodyne Note Separation marker)
            juce::Path marker;
            marker.addTriangle(hoverSplitX, yTopCut + 4.5f, hoverSplitX - 3.6f, yTopCut, hoverSplitX + 3.6f, yTopCut);
            marker.addTriangle(hoverSplitX, yBotCut - 4.5f, hoverSplitX - 3.6f, yBotCut, hoverSplitX + 3.6f, yBotCut);
            g.setColour(juce::Colour(0xffe67e32));
            g.fillPath(marker);
        }

        // Vovious-style On-Note Hover Tool Overlay (ONLY when activeTool == ToolMode::Main)
        const int vovIdx = (activeVoviousHandle != VoviousHandle::None && dragNoteIndex >= 0)
            ? dragNoteIndex : voviousNoteIndex;
        if (!paletteOpen && !vibPanelOpen && !pitchPanelOpen && !levelPanelOpen && !shortcutsPanelOpen && !appearancePanelOpen
            && activeTool == ToolMode::Main
            && dragKind != DragKind::Marquee && dragKind != DragKind::DrawCurve && dragKind != DragKind::Pan
            && vovIdx >= 0 && static_cast<size_t>(vovIdx) < notes.size()) {
            paintVoviousOverlay(g, notes[static_cast<size_t>(vovIdx)], sr, plot);
        }

        // Marquee selection box
        if (dragKind == DragKind::Marquee) {
            const auto mq = juce::Rectangle<float>::leftTopRightBottom(
                std::min(dragStartX, dragCurrX), std::min(dragStartY, dragCurrY),
                std::max(dragStartX, dragCurrX), std::max(dragStartY, dragCurrY));
            g.setColour(isClassic ? juce::Colour(0x1ab41655) : juce::Colour(0x24e67e32));
            g.fillRect(mq);
            g.setColour(isClassic ? juce::Colour(0xb8911044) : juce::Colour(0xcce67e32));
            g.drawRect(mq, 1.0f);
        }

        // Clean Zoom tool: no crosshair lines, dot, or overlay while dragging.

        // Subtle dashed host playhead reference line (never hijacks our independent Melodyne playbar!)
        const int64_t hostPh = src->lastPlayheadSample.load(std::memory_order_relaxed);
        if (hostPh >= 0 && std::abs(hostPh - editorPlayheadSample) > static_cast<int64_t>(sr * 0.02)) {
            const float hx = timeToScreenX(static_cast<double>(hostPh) / sr, plot);
            if (hx >= plot.getX() && hx <= plot.getRight()) {
                const float dash[2] = { 3.0f, 3.0f };
                g.setColour(isClassic ? juce::Colour(0x454f5666) : juce::Colour(0x4094a3b8));
                g.drawDashedLine(juce::Line<float>(hx, plot.getY(), hx, plot.getBottom()), dash, 2, 1.0f);
            }
        }

        // Independent Melodyne-style orange playbar (completely decoupled from Cubase transport!)
        if (editorPlayheadSample >= 0) {
            const float phX = timeToScreenX(static_cast<double>(editorPlayheadSample) / sr, plot);
            if (phX >= plot.getX() && phX <= plot.getRight()) {
                g.setColour(juce::Colour(0xffe67e32));
                g.drawLine(phX, plot.getY(), phX, plot.getBottom(), 1.6f);
            }
        }
    }

    g.restoreState(); // end plot clip

    // Independent Playbar pentagon cap inside timeline ruler
    if (src != nullptr && editorPlayheadSample >= 0) {
        const float phX = timeToScreenX(static_cast<double>(editorPlayheadSample) / sr, plot);
        if (phX >= plot.getX() - 6.0f && phX <= plot.getRight() + 6.0f) {
            juce::Path cap;
            cap.startNewSubPath(phX - 5.5f, kMenuBarH + kToolbarH + 4.0f);
            cap.lineTo(phX + 5.5f, kMenuBarH + kToolbarH + 4.0f);
            cap.lineTo(phX + 5.5f, kMenuBarH + kToolbarH + 12.0f);
            cap.lineTo(phX, kMenuBarH + kToolbarH + 19.0f);
            cap.lineTo(phX - 5.5f, kMenuBarH + kToolbarH + 12.0f);
            cap.closeSubPath();
            g.setColour(juce::Colour(0xffe67e32));
            g.fillPath(cap);
        }
    }

    // Melodyne Bottom-Right Vertical Blob Height Rail (3-wave + diamond icon + vertical knob slider)
    {
        const auto bs = getBlobSliderRect();
        if (bs.getHeight() >= 48.0f) {
            g.setColour(isClassic ? juce::Colour(0xffcfd2d7) : juce::Colour(0xff1a1c21));
            g.fillRect(bs);
            g.setColour(isClassic ? juce::Colour(0xff9fa4ae) : juce::Colour(0xff2a2e37));
            g.drawVerticalLine(static_cast<int>(bs.getX()), bs.getY(), bs.getBottom());
            g.drawHorizontalLine(static_cast<int>(bs.getY()), bs.getX(), bs.getRight());

            // 3 stacked wavy lines + filled diamond blob icon
            const float cx = bs.getCentreX();
            const float iy = bs.getY() + 13.0f;
            const juce::Colour iconCol = isClassic ? juce::Colour(0xff5e636d) : juce::Colour(0xff9aa1b0);
            g.setColour(iconCol);
            for (int row = 0; row < 3; ++row) {
                const float ry = iy - 4.0f + static_cast<float>(row) * 3.2f;
                juce::Path wv;
                wv.startNewSubPath(cx - 5.2f, ry);
                wv.cubicTo(cx - 3.2f, ry - 2.0f, cx - 1.2f, ry + 2.0f, cx + 0.6f, ry);
                wv.cubicTo(cx + 2.2f, ry - 1.5f, cx + 3.6f, ry, cx + 5.2f, ry);
                g.strokePath(wv, juce::PathStrokeType(1.1f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            juce::Path dm;
            dm.startNewSubPath(cx - 2.6f, iy + 0.4f);
            dm.lineTo(cx - 0.3f, iy + 2.7f);
            dm.lineTo(cx - 2.6f, iy + 5.0f);
            dm.lineTo(cx - 4.9f, iy + 2.7f);
            dm.closeSubPath();
            g.setColour(isClassic ? juce::Colour(0xff5e636d) : juce::Colour(0xffd8dde7));
            g.fillPath(dm);

            // Vertical track & solid circular knob
            const float trackTop = bs.getY() + 26.0f;
            const float trackBot = bs.getBottom() - 8.0f;
            g.setColour(isClassic ? juce::Colour(0xff6f747e) : juce::Colour(0xff5f6778));
            g.drawLine(cx, trackTop, cx, trackBot, 1.4f);

            const float frac = std::clamp((blobScale - 0.4f) / 2.0f, 0.0f, 1.0f);
            const float ky = trackBot - frac * (trackBot - trackTop);
            g.setColour(isClassic ? juce::Colour(0xff14171c) : juce::Colour(0xfff0f3f8));
            g.fillEllipse(cx - 4.2f, ky - 4.2f, 8.4f, 8.4f);
        }
    }

    // Bottom-right corner 2-axis Zoom Grip (◄ | ▼ ►)
    {
        const auto cr = getCornerZoomRect();
        g.setColour(isClassic ? juce::Colour(0xffc7cbd1) : juce::Colour(0xff16181d));
        g.fillRect(cr);
        g.setColour(isClassic ? juce::Colour(0xff9fa4ae) : juce::Colour(0xff2a2e37));
        g.drawHorizontalLine(static_cast<int>(cr.getY()), railW, W);
        g.drawVerticalLine(static_cast<int>(cr.getX()), cr.getY(), cr.getBottom());

        const float cx = cr.getCentreX();
        const float cy = cr.getCentreY();
        const juce::Colour fg = isClassic ? juce::Colour(0xff111111) : juce::Colour(0xffe6eaf2);
        const juce::Colour halo = isClassic ? juce::Colour(0xffffffff) : juce::Colour(0xff000000);

        g.setColour(halo);
        g.drawLine(cx, cy - 1.5f, cx, cy + 5.2f, 3.0f);
        g.setColour(fg);
        g.drawLine(cx, cy - 1.5f, cx, cy + 5.2f, 1.5f);

        juce::Path triTop, triL, triR;
        triTop.addTriangle(cx - 3.0f, cy - 4.8f, cx + 3.0f, cy - 4.8f, cx, cy - 1.0f);
        triL.addTriangle(cx - 2.6f, cy - 1.2f, cx - 5.8f, cy + 1.4f, cx - 2.6f, cy + 4.0f);
        triR.addTriangle(cx + 2.6f, cy - 1.2f, cx + 5.8f, cy + 1.4f, cx + 2.6f, cy + 4.0f);
        g.setColour(fg);
        g.fillPath(triTop);
        g.fillPath(triL);
        g.fillPath(triR);
    }

    // Floating Drag Tooltip
    if (showDragTooltip && dragTooltipText.isNotEmpty()) {
        g.setFont(juce::Font(11.0f, juce::Font::bold));
        const float tw = g.getCurrentFont().getStringWidthFloat(dragTooltipText) + 14.0f;
        const float tx = std::clamp(dragCurrX + 12.0f, plot.getX() + 4.0f, plot.getRight() - tw - 4.0f);
        const float ty = std::clamp(dragCurrY - 26.0f, plot.getY() + 4.0f, plot.getBottom() - 22.0f);
        const juce::Rectangle<float> tr(tx, ty, tw, 20.0f);
        g.setColour(juce::Colour(0xeb181a1f));
        g.fillRoundedRectangle(tr, 3.0f);
        g.setColour(juce::Colour(0xffe67e32));
        g.drawRoundedRectangle(tr, 3.0f, 1.0f);
        g.setColour(juce::Colours::white);
        g.drawText(dragTooltipText, tr.toNearestInt(), juce::Justification::centred);
    }

    // 6.5. Interactive Macro & Shortcut Panels (matching web UI)
    if (pitchPanelOpen || levelPanelOpen || vibPanelOpen) {
        int selCnt = static_cast<int>(selectedNoteIndices.size());
        if (selCnt == 0) {
            if (auto* vsrc = getPrimaryARASource()) selCnt = static_cast<int>(vsrc->detectedNotes.size());
        }
        if (pitchPanelOpen) paintPitchMacroPanel(g, selCnt);
        if (levelPanelOpen) paintLevelMacroPanel(g, selCnt);
        if (vibPanelOpen) paintVibratoPanel(g, selCnt);
    }
    if (shortcutsPanelOpen) paintShortcutsPanel(g);
    if (appearancePanelOpen) paintAppearancePanel(g);

    // 7. Right-click hold-drag-release Floating Tool Palette
    if (paletteOpen) paintFloatingPalette(g);
}

// ============================================================================
// Responsive Layout — NOTHING clips even inside narrow Cubase Lower Zone!
// ============================================================================
void ToneBlobAudioProcessorEditor::resized() {
    const int w = getWidth();
    isCompactWidth = (w < 840);

    // Menu Bar (26px)
    int mx = 6;
    const int menuWidths[5] = { 62, 42, 68, 58, 44 };
    for (int i = 0; i < 5; ++i) {
        menuBtns[i].setBounds(mx, 2, menuWidths[i], static_cast<int>(kMenuBarH) - 4);
        mx += menuWidths[i] + 2;
    }

    // Toolbar (42px)
    const int ty = static_cast<int>(kMenuBarH) + 8;
    keyBox.setBounds(40, ty, 52, 26);
    scaleBox.setBounds(96, ty, 94, 26);

    // Right cluster (always anchored inside w - 8 so Fit NEVER clips!)
    const int endX = w - 8;
    fitBtn.setBounds(endX - 34, ty, 34, 26);
    zoomInBtn.setBounds(endX - 60, ty, 24, 26);
    zoomOutBtn.setBounds(endX - 86, ty, 24, 26);
    redoBtn.setBounds(endX - 114, ty, 24, 26);
    undoBtn.setBounds(endX - 140, ty, 24, 26);
    const float rightLimit = static_cast<float>(endX - 148);

    // Center cluster sizes
    const float toolStripW = static_cast<float>(kNumStripTools) * 27.0f; // 189px
    const float modeW = 78.0f;
    const float readoutW = 126.0f;
    const float macroW = 4.0f * 28.0f - 2.0f; // 110px

    const float leftEnd = (w >= 1020) ? 334.0f : (w >= 960 ? 304.0f : (w >= 900 ? 274.0f : 198.0f));
    const float avail = rightLimit - leftEnd;

    showModeStrip = (avail >= toolStripW + macroW + modeW + 24.0f);
    showReadouts  = (avail >= toolStripW + macroW + modeW + readoutW + 38.0f);

    float totalCenter = toolStripW + macroW + 10.0f
        + (showModeStrip ? modeW + 8.0f : 0.0f)
        + (showReadouts ? readoutW + 8.0f : 0.0f);

    float cx = leftEnd + std::max(0.0f, (avail - totalCenter) * 0.5f);
    if (showModeStrip) {
        modeStripX = cx;
        cx += modeW + 8.0f;
    } else {
        modeStripX = -999.0f;
    }
    toolStripX = cx;
    cx += toolStripW + 8.0f;
    if (showReadouts) {
        readoutX = cx;
        cx += readoutW + 8.0f;
    } else {
        readoutX = -999.0f;
    }
    macroStripX = cx;

    const auto plot = getEditorPlotBounds();
    hScrollBar.setBounds(static_cast<int>(plot.getX()), static_cast<int>(plot.getBottom()),
                         static_cast<int>(plot.getWidth()), static_cast<int>(kScrollBarSize));
    const float vScrollH = std::max(0.0f, plot.getHeight() - kBlobControlH);
    vScrollBar.setBounds(static_cast<int>(plot.getRight()), static_cast<int>(plot.getY()),
                         static_cast<int>(kScrollBarSize), static_cast<int>(vScrollH));
    updateScrollBars();
}

// ============================================================================
// Mouse & Keyboard Interactions
// ============================================================================
void ToneBlobAudioProcessorEditor::mouseMove(const juce::MouseEvent& e) {
    if (paletteOpen) return;
    if (pitchPanelOpen) {
        const auto pp = getPitchPanelBounds();
        if (pp.contains(e.position)) {
            int nextBtn = -1;
            for (int i = 0; i < 2; ++i) if (getPitchFooterBtnRect(i).contains(e.position)) nextBtn = i;
            bool onSlider = false;
            for (int i = 0; i < 2; ++i) if (getPitchSliderRect(i).expanded(4.0f, 7.0f).contains(e.position)) onSlider = true;
            setMouseCursor(onSlider ? juce::MouseCursor::LeftRightResizeCursor
                                    : (nextBtn >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor));
            if (nextBtn != hoveredPitchBtn) { hoveredPitchBtn = nextBtn; repaint(); }
            return;
        } else if (hoveredPitchBtn != -1) {
            hoveredPitchBtn = -1; repaint();
        }
    }
    if (levelPanelOpen) {
        const auto lp = getLevelPanelBounds();
        if (lp.contains(e.position)) {
            int nextBtn = -1;
            for (int i = 0; i < 2; ++i) if (getLevelFooterBtnRect(i).contains(e.position)) nextBtn = i;
            bool onSlider = false;
            for (int i = 0; i < 3; ++i) if (getLevelSliderRect(i).expanded(4.0f, 7.0f).contains(e.position)) onSlider = true;
            setMouseCursor(onSlider ? juce::MouseCursor::LeftRightResizeCursor
                                    : (nextBtn >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor));
            if (nextBtn != hoveredLevelBtn) { hoveredLevelBtn = nextBtn; repaint(); }
            return;
        } else if (hoveredLevelBtn != -1) {
            hoveredLevelBtn = -1; repaint();
        }
    }
    if (appearancePanelOpen) {
        const auto ap = getAppearancePanelBounds();
        if (ap.contains(e.position)) {
            int nextBtn = -1;
            for (int i = 0; i < 6; ++i) if (getAppearancePresetRect(i).contains(e.position)) nextBtn = i;
            if (nextBtn < 0) for (int i = 0; i < 6; ++i) if (getAppearanceSwatchRect(i).contains(e.position)) nextBtn = 10 + i;
            if (nextBtn < 0 && getAppearanceFooterBtnRect(0).contains(e.position)) nextBtn = 20;
            if (nextBtn < 0 && getAppearanceFooterBtnRect(1).contains(e.position)) nextBtn = 21;
            if (nextBtn < 0 && getAppearanceLangBtnRect().contains(e.position)) nextBtn = 22;
            bool onSlider = false;
            for (int i = 0; i < 8; ++i) if (getAppearanceSliderRect(i).expanded(4.0f, 7.0f).contains(e.position)) onSlider = true;
            setMouseCursor(onSlider ? juce::MouseCursor::LeftRightResizeCursor
                                    : (nextBtn >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor));
            if (nextBtn != hoveredAppearanceBtn) { hoveredAppearanceBtn = nextBtn; repaint(); }
            return;
        } else if (hoveredAppearanceBtn != -1) {
            hoveredAppearanceBtn = -1; repaint();
        }
    }
    if (shortcutsPanelOpen) {
        const auto sp = getShortcutsPanelBounds();
        if (sp.contains(e.position)) {
            int nextIdx = -1;
            for (int i = 0; i < 14; ++i) if (getShortcutRowRect(i).contains(e.position)) nextIdx = i;
            int nextBtn = -1;
            for (int i = 0; i < 2; ++i) if (getShortcutFooterBtnRect(i).contains(e.position)) nextBtn = i;
            setMouseCursor((nextIdx >= 0 || nextBtn >= 0) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            if (nextIdx != hoveredShortcutIdx || nextBtn != hoveredShortcutBtn) {
                hoveredShortcutIdx = nextIdx; hoveredShortcutBtn = nextBtn; repaint();
            }
            return;
        } else if (hoveredShortcutIdx != -1 || hoveredShortcutBtn != -1) {
            hoveredShortcutIdx = -1; hoveredShortcutBtn = -1; repaint();
        }
    }
    if (vibPanelOpen) {
        const auto vp = getVibPanelBounds();
        if (vp.contains(e.position)) {
            int nextBtn = -1;
            for (int i = 0; i < 5; ++i) if (getVibPresetRect(i).contains(e.position)) nextBtn = i;
            for (int i = 0; i < 3; ++i) if (getVibFooterBtnRect(i).contains(e.position)) nextBtn = 10 + i;
            bool onSlider = false;
            for (int i = 0; i < 6; ++i) if (getVibSliderRect(i).expanded(2.0f, 5.0f).contains(e.position)) onSlider = true;
            setMouseCursor(onSlider ? juce::MouseCursor::LeftRightResizeCursor
                                    : (nextBtn >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor));
            if (nextBtn != hoveredVibBtn) { hoveredVibBtn = nextBtn; repaint(); }
            return;
        } else if (hoveredVibBtn != -1) {
            hoveredVibBtn = -1;
            repaint();
        }
    }
    if (getShortcutsToggleRect().contains(e.position)) {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
        return;
    }

    auto* src = getPrimaryARASource();
    const auto plot = getEditorPlotBounds();
    if (!src || !plot.contains(e.position)) {
        const bool hadHover = (hoveredNoteIndex != -1 || voviousNoteIndex != -1
            || hoveredVoviousHandle != VoviousHandle::None || hoveredTransitionIndex != -1
            || hoverSplitNote != -1 || hoveredCurveNodeIndex != -1 || hoveredDraftBtn != 0);
        hoveredNoteIndex = -1;
        voviousNoteIndex = -1;
        hoveredVoviousHandle = VoviousHandle::None;
        hoveredTransitionIndex = -1;
        hoverSplitNote = -1;
        hoverSplitX = -1.0f;
        hoveredCurveNodeIndex = -1;
        hoveredDraftBtn = 0;
        if (getBlobSliderRect().contains(e.position))
            setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
        else if (getCornerZoomRect().contains(e.position))
            setMouseCursor(juce::MouseCursor::DraggingHandCursor);
        else
            setMouseCursor(juce::MouseCursor::NormalCursor);
        if (hadHover) repaint();
        return;
    }

    const double sr = std::max(8000.0, src->getSampleRate());
    const int prevHovNote = hoveredNoteIndex;
    const int prevVovNote = voviousNoteIndex;
    const VoviousHandle prevVovHandle = hoveredVoviousHandle;
    const int prevTrans = hoveredTransitionIndex;
    const int prevSplitNote = hoverSplitNote;
    const float prevSplitX = hoverSplitX;
    const int prevDraftBtn = hoveredDraftBtn;
    const int prevCurveNode = hoveredCurveNodeIndex;

    // Hover check on floating Vovious [ ✕ | ✓ ] bar, draft circle nodes & cosine curve segments
    const int prevInsertNote = hoveredCurveInsertNote;
    hoveredDraftBtn = 0;
    hoveredCurveNodeIndex = -1;
    hoveredCurveInsertNote = -1;
    if (draftCurveNoteIndex >= 0 && static_cast<size_t>(draftCurveNoteIndex) < src->detectedNotes.size()) {
        const auto& db = src->detectedNotes[static_cast<size_t>(draftCurveNoteIndex)];
        const auto bar = getDraftBarBounds(db, sr, plot);
        if (bar.contains(e.position)) {
            hoveredDraftBtn = (e.position.x < bar.getCentreX()) ? 1 : 2;
            setMouseCursor(juce::MouseCursor::PointingHandCursor);
            if (hoveredDraftBtn != prevDraftBtn || hoveredCurveNodeIndex != prevCurveNode || hoveredCurveInsertNote != prevInsertNote) repaint();
            return;
        }
        const float x1 = timeToScreenX(static_cast<double>(db.startSample) / sr, plot);
        const float x2 = timeToScreenX(static_cast<double>(db.endSample) / sr, plot);
        const float bw = std::max(10.0f, x2 - x1);
        for (size_t k = 0; k < draftCurveNodes.size(); ++k) {
            const float px = x1 + draftCurveNodes[k].t * bw;
            const float py = midiToScreenY(db.targetMidi + draftCurveNodes[k].offset, plot);
            if (e.position.getDistanceFrom({ px, py }) <= 9.0f) {
                hoveredCurveNodeIndex = static_cast<int>(k);
                setMouseCursor(juce::MouseCursor::DraggingHandCursor);
                if (hoveredDraftBtn != prevDraftBtn || hoveredCurveNodeIndex != prevCurveNode || hoveredCurveInsertNote != prevInsertNote) repaint();
                return;
            }
        }
    }
    if (activeTool == ToolMode::Draw) {
        auto checkSegHover = [&](int ni, const std::vector<toneblob::CurveNode>& pts) -> bool {
            if (pts.size() < 2) return false;
            const auto& nb = src->detectedNotes[static_cast<size_t>(ni)];
            const float x1 = timeToScreenX(static_cast<double>(nb.startSample) / sr, plot);
            const float x2 = timeToScreenX(static_cast<double>(nb.endSample) / sr, plot);
            const float bw = std::max(10.0f, x2 - x1);
            const float fx = x1 + pts.front().t * bw;
            const float lx = x1 + pts.back().t * bw;
            if (e.position.x < fx - 9.0f || e.position.x > lx + 9.0f) return false;
            const float tn = std::clamp((e.position.x - x1) / bw, pts.front().t, pts.back().t);
            bool hit = false;
            const float off = toneblob::OfflinePitchEngine::evaluateCustomCurve(pts, tn, hit);
            if (!hit) return false;
            const float cy = midiToScreenY(nb.targetMidi + off, plot);
            if (std::abs(e.position.y - cy) <= 9.0f) {
                hoveredCurveInsertNote = ni;
                hoveredCurveInsertT = tn;
                hoveredCurveInsertOff = off;
                setMouseCursor(juce::MouseCursor::CrosshairCursor);
                return true;
            }
            return false;
        };
        if (draftCurveNoteIndex >= 0 && static_cast<size_t>(draftCurveNoteIndex) < src->detectedNotes.size()
            && checkSegHover(draftCurveNoteIndex, draftCurveNodes)) {
            repaint();
            return;
        }
        for (int ni = static_cast<int>(src->detectedNotes.size()) - 1; ni >= 0; --ni) {
            if (ni == draftCurveNoteIndex) continue;
            if (checkSegHover(ni, src->detectedNotes[static_cast<size_t>(ni)].customCurve)) {
                repaint();
                return;
            }
        }
    }

    const int prevMergeLeft = hoverMergeLeftIdx;
    hoverSplitNote = -1;
    hoverSplitX = -1.0f;
    hoverMergeLeftIdx = -1;
    if (activeTool == ToolMode::Pitch) {
        hoveredTransitionIndex = hitTestTransitionArc(e.position, src->detectedNotes, plot, sr);
    } else {
        hoveredTransitionIndex = -1;
    }

    // Sticky Vovious overlay check — ONLY active in ToolMode::Main!
    VoviousHandle nextVovHandle = VoviousHandle::None;
    int nextVovNote = -1;
    const bool allowVovious = (activeTool == ToolMode::Main);
    if (allowVovious && voviousNoteIndex >= 0 && static_cast<size_t>(voviousNoteIndex) < src->detectedNotes.size()) {
        bool insideZone = false;
        nextVovHandle = hitTestVoviousHandle(e.position, src->detectedNotes[static_cast<size_t>(voviousNoteIndex)],
                                             sr, plot, insideZone);
        if (insideZone) nextVovNote = voviousNoteIndex;
    }

    int edge = 0;
    if (activeTool == ToolMode::Split) {
        float smX = -1.0f, smY = 0.0f;
        hoverMergeLeftIdx = findAdjacentSeamAt(e.position, src->detectedNotes, plot, sr, smX, smY);
        if (hoverMergeLeftIdx >= 0) {
            hoverMergeX = smX;
            hoverMergeYMid = smY;
        }
    }
    hoveredNoteIndex = (hoverMergeLeftIdx >= 0) ? -1 : hitTestNoteAt(e.position, src->detectedNotes, plot, sr, edge);
    if (activeTool == ToolMode::Split && hoverMergeLeftIdx < 0 && hoveredNoteIndex >= 0) {
        hoverSplitNote = hoveredNoteIndex;
        hoverSplitX = e.position.x;
    }

    if (allowVovious) {
        if (nextVovHandle == VoviousHandle::None && hoveredNoteIndex >= 0) {
            nextVovNote = hoveredNoteIndex;
            bool insideZone = false;
            nextVovHandle = hitTestVoviousHandle(e.position, src->detectedNotes[static_cast<size_t>(hoveredNoteIndex)],
                                                 sr, plot, insideZone);
        }
    } else {
        nextVovNote = -1;
        nextVovHandle = VoviousHandle::None;
    }

    voviousNoteIndex = nextVovNote;
    hoveredVoviousHandle = nextVovHandle;

    // Cursor priority: Merge seam > Vovious handle > Golden Transition arc > Edge trim > Active tool icon!
    if (activeTool == ToolMode::Split && hoverMergeLeftIdx >= 0) {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    } else if (hoveredVoviousHandle == VoviousHandle::BtnAudition || hoveredVoviousHandle == VoviousHandle::BtnReset) {
        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    } else if (hoveredVoviousHandle == VoviousHandle::TrimL || hoveredVoviousHandle == VoviousHandle::TrimR) {
        setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
    } else if (hoveredVoviousHandle != VoviousHandle::None) {
        setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    } else if (hoveredTransitionIndex >= 0) {
        setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
    } else if (hoveredNoteIndex >= 0 && edge != 0 && (activeTool == ToolMode::Main || activeTool == ToolMode::Timing)) {
        setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
    } else {
        setMouseCursor(getActiveToolCursor());
    }

    if (hoveredNoteIndex != prevHovNote || voviousNoteIndex != prevVovNote
        || hoveredVoviousHandle != prevVovHandle || hoveredTransitionIndex != prevTrans
        || hoveredDraftBtn != prevDraftBtn || hoveredCurveNodeIndex != prevCurveNode
        || hoveredCurveInsertNote != prevInsertNote
        || hoverSplitNote != prevSplitNote || hoverMergeLeftIdx != prevMergeLeft
        || (hoverSplitNote >= 0 && std::abs(hoverSplitX - prevSplitX) > 0.5f)) {
        repaint();
    }
}

void ToneBlobAudioProcessorEditor::mouseExit(const juce::MouseEvent&) {
    if (dragKind != DragKind::None || paletteOpen) return;
    hoveredNoteIndex = -1;
    voviousNoteIndex = -1;
    hoveredVoviousHandle = VoviousHandle::None;
    hoveredTransitionIndex = -1;
    hoveredCurveInsertNote = -1;
    hoverSplitNote = -1;
    hoverSplitX = -1.0f;
    repaint();
}

void ToneBlobAudioProcessorEditor::mouseDown(const juce::MouseEvent& e) {
    grabKeyboardFocus();
    if (e.mods.isRightButtonDown()) {
        paletteOpen = true;
        paletteDragged = false;
        paletteOrigin = e.position;
        paletteDownPos = e.position;
        hoveredPaletteIndex = hitTestPaletteIndex(e.position);
        repaint();
        return;
    }

    // Handle Keyboard Shortcuts toggle icon in menu bar
    if (getShortcutsToggleRect().contains(e.position)) {
        openShortcutsPanel();
        return;
    }

    // Handle interactive Appearance & Colors panel
    if (appearancePanelOpen) {
        const auto ap = getAppearancePanelBounds();
        if (ap.contains(e.position)) {
            if (getAppearanceLangBtnRect().contains(e.position)) {
                appearanceLangVi = !appearanceLangVi;
                saveSettings();
                repaint();
                return;
            }
            for (int i = 0; i < 6; ++i) {
                if (getAppearancePresetRect(i).contains(e.position)) { applyAppearancePreset(i); return; }
            }
            for (int i = 0; i < 6; ++i) {
                if (getAppearanceSwatchRect(i).contains(e.position)) {
                    noteHue = kNoteSwatches[i].hue;
                    appearancePresetIdx = -1;
                    saveSettings();
                    repaint();
                    return;
                }
            }
            for (int i = 0; i < 8; ++i) {
                const auto srRect = getAppearanceSliderRect(i);
                if (srRect.expanded(4.0f, 7.0f).contains(e.position)) {
                    const float mins[8] = { -40.0f, 50.0f, 0.0f, 0.0f, -180.0f, 60.0f, 60.0f, 30.0f };
                    const float maxs[8] = { 40.0f, 160.0f, 360.0f, 100.0f, 180.0f, 140.0f, 160.0f, 160.0f };
                    const float frac = std::clamp((e.position.x - (srRect.getX() + 5.0f)) / std::max(1.0f, srRect.getWidth() - 10.0f), 0.0f, 1.0f);
                    const float val = mins[i] + frac * (maxs[i] - mins[i]);
                    if (i == 0) bgBrightness = val;
                    else if (i == 1) bgContrast = val;
                    else if (i == 2) bgHue = val;
                    else if (i == 3) bgTint = val;
                    else if (i == 4) noteHue = val;
                    else if (i == 5) noteBrightness = val;
                    else if (i == 6) noteContrast = val;
                    else noteSaturation = val;
                    appearancePresetIdx = -1;
                    activeAppearanceSlider = i;
                    dragKind = DragKind::AppearanceSlider;
                    repaint();
                    return;
                }
            }
            if (getAppearanceFooterBtnRect(0).contains(e.position)) { resetAppearanceSettings(); return; }
            if (getAppearanceFooterBtnRect(1).contains(e.position)) { closeAllFloatingPanels(); repaint(); return; }
            return;
        }
        closeAllFloatingPanels();
        repaint();
    }

    // Handle interactive Shortcuts Settings panel
    if (shortcutsPanelOpen) {
        const auto sp = getShortcutsPanelBounds();
        if (sp.contains(e.position)) {
            for (int i = 0; i < 14; ++i) {
                if (getShortcutRowRect(i).contains(e.position)) {
                    capturingToolIdx = (capturingToolIdx == i) ? -1 : i;
                    repaint();
                    return;
                }
            }
            if (getShortcutFooterBtnRect(0).contains(e.position)) { resetShortcuts(); return; }
            if (getShortcutFooterBtnRect(1).contains(e.position)) { closeAllFloatingPanels(); repaint(); return; }
            return;
        }
        closeAllFloatingPanels();
        repaint();
    }

    // Handle interactive Correct Pitch Macro panel
    if (pitchPanelOpen) {
        const auto pp = getPitchPanelBounds();
        if (pp.contains(e.position)) {
            for (int i = 0; i < 2; ++i) {
                const auto srRect = getPitchSliderRect(i);
                if (srRect.expanded(4.0f, 7.0f).contains(e.position)) {
                    const float frac = std::clamp((e.position.x - (srRect.getX() + 5.0f)) / std::max(1.0f, srRect.getWidth() - 10.0f), 0.0f, 1.0f);
                    if (i == 0) pitchMacroCenter = frac * 100.0f;
                    else pitchMacroDrift = frac * 100.0f;
                    activePitchSlider = i;
                    dragKind = DragKind::PitchSlider;
                    repaint();
                    return;
                }
            }
            if (getPitchFooterBtnRect(0).contains(e.position)) { pitchPanelOpen = false; activePitchSlider = -1; repaint(); return; }
            if (getPitchFooterBtnRect(1).contains(e.position)) { applyPitchMacro(); pitchPanelOpen = false; activePitchSlider = -1; repaint(); return; }
            return;
        }
        if (!getMacroBtnRect(0).contains(e.position)) {
            pitchPanelOpen = false;
            activePitchSlider = -1;
            repaint();
        }
    }

    // Handle interactive Leveling Macro panel
    if (levelPanelOpen) {
        const auto lp = getLevelPanelBounds();
        if (lp.contains(e.position)) {
            for (int i = 0; i < 3; ++i) {
                const auto srRect = getLevelSliderRect(i);
                if (srRect.expanded(4.0f, 7.0f).contains(e.position)) {
                    const float frac = std::clamp((e.position.x - (srRect.getX() + 5.0f)) / std::max(1.0f, srRect.getWidth() - 10.0f), 0.0f, 1.0f);
                    if (i == 0) lvlSoftBoostPct = frac * 100.0f;
                    else if (i == 1) lvlLoudCutPct = frac * 100.0f;
                    else lvlSibilantDb = -18.0f + frac * 30.0f;
                    activeLevelSlider = i;
                    dragKind = DragKind::LevelSlider;
                    repaint();
                    return;
                }
            }
            if (getLevelFooterBtnRect(0).contains(e.position)) { levelPanelOpen = false; activeLevelSlider = -1; repaint(); return; }
            if (getLevelFooterBtnRect(1).contains(e.position)) { applyLevelMacro(); levelPanelOpen = false; activeLevelSlider = -1; repaint(); return; }
            return;
        }
        if (!getMacroBtnRect(2).contains(e.position)) {
            levelPanelOpen = false;
            activeLevelSlider = -1;
            repaint();
        }
    }

    // Handle interactive Vibrato Editor Panel clicks/drags
    if (vibPanelOpen) {
        const auto vp = getVibPanelBounds();
        if (vp.contains(e.position)) {
            for (int i = 0; i < 5; ++i) {
                if (getVibPresetRect(i).contains(e.position)) {
                    if (i == 0) { vibDepthCents = 38.0f; vibOnsetPct = 42.0f; vibRateHz = 5.4f; vibNaturalPct = 78.0f; vibFadeInPct = 50.0f; vibTailDropCents = -6.0f; }
                    else if (i == 1) { vibDepthCents = 54.0f; vibOnsetPct = 32.0f; vibRateHz = 5.1f; vibNaturalPct = 85.0f; vibFadeInPct = 62.0f; vibTailDropCents = -14.0f; }
                    else if (i == 2) { vibDepthCents = 30.0f; vibOnsetPct = 48.0f; vibRateHz = 6.0f; vibNaturalPct = 55.0f; vibFadeInPct = 38.0f; vibTailDropCents = 0.0f; }
                    else if (i == 3) { vibDepthCents = 68.0f; vibOnsetPct = 26.0f; vibRateHz = 6.4f; vibNaturalPct = 70.0f; vibFadeInPct = 35.0f; vibTailDropCents = -18.0f; }
                    else if (i == 4) { vibDepthCents = 0.0f; vibOnsetPct = 40.0f; vibRateHz = 5.5f; vibNaturalPct = 50.0f; vibFadeInPct = 45.0f; vibTailDropCents = 0.0f; applyVibratoParamsToSelected(false); return; }
                    repaint();
                    return;
                }
            }
            for (int i = 0; i < 6; ++i) {
                const auto srRect = getVibSliderRect(i);
                if (srRect.expanded(4.0f, 7.0f).contains(e.position)) {
                    const float frac = std::clamp((e.position.x - (srRect.getX() + 5.0f)) / std::max(1.0f, srRect.getWidth() - 10.0f), 0.0f, 1.0f);
                    if (i == 0) vibDepthCents = frac * 120.0f;
                    else if (i == 1) vibOnsetPct = frac * 85.0f;
                    else if (i == 2) vibRateHz = 2.5f + frac * 6.5f;
                    else if (i == 3) vibNaturalPct = frac * 100.0f;
                    else if (i == 4) vibFadeInPct = 10.0f + frac * 90.0f;
                    else if (i == 5) vibTailDropCents = -45.0f + frac * 90.0f;
                    activeVibSlider = i;
                    dragKind = DragKind::VibSlider;
                    repaint();
                    return;
                }
            }
            if (getVibFooterBtnRect(0).contains(e.position)) { bakeVibratoToVoviousDraw(); return; }
            if (getVibFooterBtnRect(1).contains(e.position)) { vibPanelOpen = false; activeVibSlider = -1; repaint(); return; }
            if (getVibFooterBtnRect(2).contains(e.position)) { applyVibratoParamsToSelected(vibDepthCents > 0.1f); vibPanelOpen = false; repaint(); return; }
            return;
        }
        // Clicking outside panel closes it (unless clicking the vibrato macro button, which toggles below)
        if (!getMacroBtnRect(3).contains(e.position)) {
            vibPanelOpen = false;
            activeVibSlider = -1;
            repaint();
        }
    }

    // Track rail toggle
    if (getTrackToggleRect().contains(e.position)) {
        showTrackRail = !showTrackRail;
        saveSettings();
        resized();
        repaint();
        return;
    }

    // Left Track Rail quick controls (Auto Scale, Tiếng khi nhấn nốt, Nốt gốc xám)
    if (showTrackRail && !isCompactWidth) {
        if (getRailAutoKeyRect().contains(e.position)) {
            autoDetectKeyAndScale();
            repaint();
            return;
        }
        if (getRailAuditionRect().contains(e.position)) {
            noteAuditionEnabled = !noteAuditionEnabled;
            saveSettings();
            repaint();
            return;
        }
        if (getRailOriginalNotesRect().contains(e.position)) {
            showOriginalNotes = !showOriginalNotes;
            saveSettings();
            repaint();
            return;
        }
    }

    // Independent Play/Stop toggle
    {
        const auto pr = getPlayToggleRect();
        const bool playVisible = (pr.getRight() < modeStripX - 4.0f || (!showModeStrip && pr.getRight() < toolStripX - 4.0f));
        if (playVisible && pr.contains(e.position)) {
            if (!soloMode && lastTimerHostPlaying) {
                return;
            }
            toggleEditorPlayback();
            return;
        }
    }

    // Note Audition On/Off Speaker toggle
    {
        const auto ar = getAuditionToggleRect();
        const bool audVisible = (ar.getRight() < modeStripX - 4.0f || (!showModeStrip && ar.getRight() < toolStripX - 4.0f));
        if (audVisible && ar.contains(e.position)) {
            noteAuditionEnabled = !noteAuditionEnabled;
            saveSettings();
            repaint();
            return;
        }
    }

    // Solo (S) toggle: OFF = play with host music, ON = Space solos vocal inside VST
    {
        const auto srBtn = getSoloToggleRect();
        const bool soloVisible = (srBtn.getRight() < modeStripX - 4.0f || (!showModeStrip && srBtn.getRight() < toolStripX - 4.0f));
        if (soloVisible && srBtn.contains(e.position)) {
            soloMode = !soloMode;
            if (auto* rsrc = getPrimaryARASource()) {
                rsrc->editorSoloMode.store(soloMode, std::memory_order_relaxed);
            }
            repaint();
            return;
        }
    }

    // Timeline ruler click: seek independent playbar directly (works anywhere including past clip end!)
    {
        const auto plotR = getEditorPlotBounds();
        if (e.position.x >= plotR.getX() && e.position.x <= plotR.getRight()
            && e.position.y >= kMenuBarH + kToolbarH && e.position.y < plotR.getY()) {
            if (auto* rsrc = getPrimaryARASource()) {
                const double rsr = std::max(8000.0, rsrc->getSampleRate());
                const double clickSec = std::max(0.0, screenXToTime(e.position.x, plotR));
                const int64_t samp = static_cast<int64_t>(clickSec * rsr);
                editorPlayheadSample = samp;
                if (editorIsPlaying) startEditorPlaybackFrom(samp);
                else repaint();
            }
            return;
        }
    }

    // 3-Button Mode Toggle (Tuned / Bypass / # Scale Snap)
    if (showModeStrip) {
        if (getModeToggleRect(0).contains(e.position)) {
            isBypassed = false;
            audioProcessor.editorBypassed.store(false, std::memory_order_relaxed);
            repaint(); return;
        }
        if (getModeToggleRect(1).contains(e.position)) {
            isBypassed = !isBypassed;
            audioProcessor.editorBypassed.store(isBypassed, std::memory_order_relaxed);
            repaint(); return;
        }
        if (getModeToggleRect(2).contains(e.position)) {
            snapToScale = !snapToScale;
            audioProcessor.editorSnapToScale.store(snapToScale, std::memory_order_relaxed);
            repaint(); return;
        }
    }

    // Tool strip click
    const int toolIdx = hitTestToolStrip(e.position);
    if (toolIdx >= 0) {
        activeTool = kStripOrder[toolIdx];
        hoveredTransitionIndex = -1;
        if (activeTool != ToolMode::Main) {
            voviousNoteIndex = -1;
            hoveredVoviousHandle = VoviousHandle::None;
        }
        if (activeTool != ToolMode::Draw && draftCurveNoteIndex >= 0) {
            commitDraftCurve();
        }
        setMouseCursor(getActiveToolCursor());
        repaint();
        return;
    }

    // Macro buttons click
    for (int i = 0; i < 4; ++i) {
        if (getMacroBtnRect(i).contains(e.position)) {
            if (i == 0) openPitchMacroPopup();
            else if (i == 1) openTimeMacroPopup();
            else if (i == 2) openLevelMacroPopup();
            else openVibratoPopup();
            return;
        }
    }

    // Bottom-right Melodyne Blob Height Slider
    {
        const auto bs = getBlobSliderRect();
        if (bs.contains(e.position)) {
            const float trackTop = bs.getY() + 26.0f;
            const float trackBot = bs.getBottom() - 8.0f;
            if (e.position.y >= trackTop - 6.0f) {
                const float frac = std::clamp((trackBot - e.position.y) / std::max(1.0f, trackBot - trackTop), 0.0f, 1.0f);
                blobScale = std::clamp(0.4f + frac * 2.0f, 0.4f, 2.4f);
            }
            dragKind = DragKind::BlobScaleDrag;
            dragStartY = e.position.y;
            dragInitBlobScale = blobScale;
            repaint();
            return;
        }
    }

    // Bottom-right Corner 2-axis Zoom Grip (◄ | ▼ ►)
    if (getCornerZoomRect().contains(e.position)) {
        const auto plotC = getEditorPlotBounds();
        dragKind = DragKind::CornerZoom;
        dragStartX = e.position.x;
        dragStartY = e.position.y;
        dragCurrX = e.position.x;
        dragCurrY = e.position.y;
        dragInitViewSpan = viewSpanSec;
        dragInitViewMinMidi = viewMinMidi;
        dragInitViewMaxMidi = viewMaxMidi;
        zoomAnchorTime = std::max(0.0, screenXToTime(plotC.getCentreX(), plotC));
        zoomAnchorMidi = screenYToMidi(plotC.getCentreY(), plotC);
        return;
    }

    auto* src = getPrimaryARASource();
    if (!src) return;
    const auto plot = getEditorPlotBounds();
    if (!plot.contains(e.position)) return;
    const double sr = std::max(8000.0, src->getSampleRate());

    dragStartX = e.position.x;
    dragStartY = e.position.y;
    dragCurrX = e.position.x;
    dragCurrY = e.position.y;
    showDragTooltip = false;

    // Cubase-style middle-mouse drag panning from ANY active tool (shows closed grabbing-hand fist cursor)
    if (e.mods.isMiddleButtonDown() || activeTool == ToolMode::Pan) {
        dragKind = DragKind::Pan;
        dragInitViewStart = viewStartSec;
        dragInitViewMinMidi = viewMinMidi;
        setMouseCursor(grabbingHandCursor);
        return;
    }

    if (activeTool == ToolMode::Zoom) {
        dragKind = DragKind::ZoomDrag;
        dragInitViewSpan = viewSpanSec;
        dragInitViewMinMidi = viewMinMidi;
        dragInitViewMaxMidi = viewMaxMidi;
        zoomAnchorTime = std::max(0.0, screenXToTime(e.position.x, plot));
        zoomAnchorMidi = screenYToMidi(e.position.y, plot);
        zoomDidDrag = false;
        zoomAltDown = e.mods.isAltDown();
        repaint();
        return;
    }

    // Vovious draft [ ✕ | ✓ ] pill bar hit-test (works even before checking Draw tool)
    if (draftCurveNoteIndex >= 0 && static_cast<size_t>(draftCurveNoteIndex) < src->detectedNotes.size()) {
        const auto bar = getDraftBarBounds(src->detectedNotes[static_cast<size_t>(draftCurveNoteIndex)], sr, plot);
        if (bar.contains(e.position)) {
            if (e.position.x < bar.getCentreX()) cancelDraftCurve();
            else commitDraftCurve();
            return;
        }
    }

    // Smart Vovious Draw tool: drag node, click segment to insert & drag, short-click note to anchor, or freehand stroke!
    if (activeTool == ToolMode::Draw) {
        // 1. Prefer dragging nodes of the active draft curve
        if (draftCurveNoteIndex >= 0 && static_cast<size_t>(draftCurveNoteIndex) < src->detectedNotes.size()) {
            const auto& db = src->detectedNotes[static_cast<size_t>(draftCurveNoteIndex)];
            const float x1 = timeToScreenX(static_cast<double>(db.startSample) / sr, plot);
            const float x2 = timeToScreenX(static_cast<double>(db.endSample) / sr, plot);
            const float bw = std::max(10.0f, x2 - x1);
            for (size_t k = 0; k < draftCurveNodes.size(); ++k) {
                const float px = x1 + draftCurveNodes[k].t * bw;
                const float py = midiToScreenY(db.targetMidi + draftCurveNodes[k].offset, plot);
                if (e.position.getDistanceFrom({ px, py }) <= 9.5f) {
                    dragKind = DragKind::DragCurveNode;
                    dragNoteIndex = draftCurveNoteIndex;
                    dragCurveNodeIndex = static_cast<int>(k);
                    dragCurveNodeStartOffset = draftCurveNodes[k].offset;
                    repaint();
                    return;
                }
            }
        }
        // 2. Also allow dragging nodes on any already-committed curve (auto-opens draft for that note!)
        for (size_t i = 0; i < src->detectedNotes.size(); ++i) {
            const auto& nb = src->detectedNotes[i];
            if (nb.customCurve.size() < 2) continue;
            const float x1 = timeToScreenX(static_cast<double>(nb.startSample) / sr, plot);
            const float x2 = timeToScreenX(static_cast<double>(nb.endSample) / sr, plot);
            const float bw = std::max(10.0f, x2 - x1);
            for (size_t k = 0; k < nb.customCurve.size(); ++k) {
                const float px = x1 + nb.customCurve[k].t * bw;
                const float py = midiToScreenY(nb.targetMidi + nb.customCurve[k].offset, plot);
                if (e.position.getDistanceFrom({ px, py }) <= 9.5f) {
                    if (draftCurveNoteIndex >= 0 && draftCurveNoteIndex != static_cast<int>(i)) commitDraftCurve();
                    pushUndo();
                    draftCurveNoteIndex = static_cast<int>(i);
                    draftCurveBackup = nb.customCurve;
                    draftCurveNodes = nb.customCurve;
                    dragKind = DragKind::DragCurveNode;
                    dragNoteIndex = static_cast<int>(i);
                    dragCurveNodeIndex = static_cast<int>(k);
                    dragCurveNodeStartOffset = draftCurveNodes[k].offset;
                    repaint();
                    return;
                }
            }
        }
        // 3. Click directly on an existing cosine curve segment -> insert anchor node & immediately drag!
        auto tryInsertOnSeg = [&](int ni, const std::vector<toneblob::CurveNode>& pts, bool alreadyDraft) -> bool {
            if (pts.size() < 2) return false;
            const auto& nb = src->detectedNotes[static_cast<size_t>(ni)];
            const float x1 = timeToScreenX(static_cast<double>(nb.startSample) / sr, plot);
            const float x2 = timeToScreenX(static_cast<double>(nb.endSample) / sr, plot);
            const float bw = std::max(10.0f, x2 - x1);
            if (e.position.x < x1 + pts.front().t * bw - 9.0f || e.position.x > x1 + pts.back().t * bw + 9.0f) return false;
            const float tn = std::clamp((e.position.x - x1) / bw, pts.front().t, pts.back().t);
            bool hit = false;
            const float off = toneblob::OfflinePitchEngine::evaluateCustomCurve(pts, tn, hit);
            if (!hit) return false;
            const float cy = midiToScreenY(nb.targetMidi + off, plot);
            if (std::abs(e.position.y - cy) > 9.0f) return false;

            if (!alreadyDraft) {
                if (draftCurveNoteIndex >= 0 && draftCurveNoteIndex != ni) commitDraftCurve();
                pushUndo();
                draftCurveNoteIndex = ni;
                draftCurveBackup = nb.customCurve;
                draftCurveNodes = nb.customCurve;
            }
            size_t insIdx = draftCurveNodes.size();
            for (size_t k = 0; k < draftCurveNodes.size(); ++k) {
                if (draftCurveNodes[k].t > tn) { insIdx = k; break; }
            }
            draftCurveNodes.insert(draftCurveNodes.begin() + static_cast<std::ptrdiff_t>(insIdx), { tn, off });
            src->detectedNotes[static_cast<size_t>(ni)].customCurve = draftCurveNodes;
            dragKind = DragKind::DragCurveNode;
            dragNoteIndex = ni;
            dragCurveNodeIndex = static_cast<int>(insIdx);
            dragCurveNodeStartOffset = off;
            hoveredCurveInsertNote = -1;
            selectedNoteIndices.clear();
            selectedNoteIndices.insert(ni);
            primarySelectedIndex = ni;
            syncNotesToAudio();
            repaint();
            return true;
        };
        if (draftCurveNoteIndex >= 0 && static_cast<size_t>(draftCurveNoteIndex) < src->detectedNotes.size()
            && tryInsertOnSeg(draftCurveNoteIndex, draftCurveNodes, true)) {
            return;
        }
        for (int ni = static_cast<int>(src->detectedNotes.size()) - 1; ni >= 0; --ni) {
            if (ni == draftCurveNoteIndex) continue;
            if (tryInsertOnSeg(ni, src->detectedNotes[static_cast<size_t>(ni)].customCurve, false)) return;
        }

        // 4. Otherwise start a pending anchor / freehand stroke (committing any open draft on another note)
        int hitEdgeTmp = 0;
        const int clickedNote = hitTestNoteAt(e.position, src->detectedNotes, plot, sr, hitEdgeTmp);
        if (draftCurveNoteIndex >= 0 && clickedNote != draftCurveNoteIndex) commitDraftCurve();
        pushUndo();
        dragKind = DragKind::DrawCurve;
        dragNoteIndex = clickedNote;
        drawPendingAnchor = (clickedNote >= 0);
        float startMidi = std::clamp(screenYToMidi(e.position.y, plot), kMinMidiLimit, kMaxMidiLimit);
        if (e.mods.isShiftDown()) {
            const auto params = audioProcessor.readPitchParams();
            startMidi = snapToScale
                ? toneblob::OfflinePitchEngine::snapToScale(startMidi, params.keyRoot, params.scale)
                : std::round(startMidi);
        }
        drawStrokeWorld.clear();
        drawStrokeWorld.push_back({ std::max(0.0, screenXToTime(e.position.x, plot)), startMidi });
        repaint();
        return;
    }

    // Vovious-style On-Note Hover Handles & Buttons (ONLY in ToolMode::Main!)
    if (activeTool == ToolMode::Main
        && voviousNoteIndex >= 0 && static_cast<size_t>(voviousNoteIndex) < src->detectedNotes.size()) {
        bool insideZone = false;
        const auto vh = hitTestVoviousHandle(e.position, src->detectedNotes[static_cast<size_t>(voviousNoteIndex)],
                                             sr, plot, insideZone);
        if (vh != VoviousHandle::None) {
            auto& b = src->detectedNotes[static_cast<size_t>(voviousNoteIndex)];
            selectedNoteIndices.clear();
            selectedNoteIndices.insert(voviousNoteIndex);
            primarySelectedIndex = voviousNoteIndex;

            if (vh == VoviousHandle::BtnAudition) {
                auditionNoteAt(voviousNoteIndex, true);
                repaint();
                return;
            }
            if (vh == VoviousHandle::BtnReset) {
                pushUndo();
                b.targetMidi = b.origMidi;
                b.startSample = b.origStartSample;
                b.endSample = b.origEndSample;
                b.driftPct = 100.0f;
                b.modulationPct = 100.0f;
                b.formantShift = 0.0f;
                b.gainDb = 0.0f;
                b.attackPct = 100.0f;
                b.transitionMs = 18.0f;
                b.transitionSmoothPct = 20.0f;
                b.vibEnabled = false;
                b.customCurve.clear();
                syncNotesToAudio();
                auditionNoteAt(voviousNoteIndex);
                repaint();
                return;
            }

            pushUndo();
            dragInitNotes = src->detectedNotes;
            dragInitStartSample = b.startSample;
            dragInitEndSample = b.endSample;
            dragNoteIndex = voviousNoteIndex;
            activeVoviousHandle = vh;
            if (vh == VoviousHandle::DriftTopL) { dragKind = DragKind::NoteDrift; dragInitVal = b.driftPct; }
            else if (vh == VoviousHandle::GainTopC) { dragKind = DragKind::NoteAmp; dragInitVal = b.gainDb; }
            else if (vh == VoviousHandle::FormantTopR) { dragKind = DragKind::NoteFormant; dragInitVal = b.formantShift; }
            else if (vh == VoviousHandle::TrimL) { dragKind = DragKind::NoteResizeLeft; }
            else if (vh == VoviousHandle::TrimR) { dragKind = DragKind::NoteResizeRight; }
            else if (vh == VoviousHandle::SmoothBotL) { dragKind = DragKind::Transition; dragInitVal = b.transitionSmoothPct; }
            else if (vh == VoviousHandle::ModBotC) { dragKind = DragKind::NoteMod; dragInitVal = b.modulationPct; }
            else if (vh == VoviousHandle::FadeBotR) { dragKind = DragKind::NoteFade; dragInitVal = b.transitionMs; }
            repaint();
            return;
        }
    }

    // Pitch tool golden transition arc drag
    if (activeTool == ToolMode::Pitch) {
        const int tIdx = hitTestTransitionArc(e.position, src->detectedNotes, plot, sr);
        if (tIdx >= 0) {
            pushUndo();
            dragKind = DragKind::Transition;
            dragNoteIndex = tIdx;
            dragInitVal = src->detectedNotes[static_cast<size_t>(tIdx)].transitionSmoothPct;
            return;
        }
    }

    // Split tool requires double-click to cut or merge (single click only selects).

    int edge = 0;
    const int hitIdx = hitTestNoteAt(e.position, src->detectedNotes, plot, sr, edge);
    if (hitIdx >= 0) {
        auto& b = src->detectedNotes[static_cast<size_t>(hitIdx)];
        if (e.mods.isShiftDown()) {
            if (selectedNoteIndices.count(hitIdx)) selectedNoteIndices.erase(hitIdx);
            else selectedNoteIndices.insert(hitIdx);
        } else if (selectedNoteIndices.count(hitIdx) == 0) {
            selectedNoteIndices.clear();
            selectedNoteIndices.insert(hitIdx);
        }
        primarySelectedIndex = hitIdx;
        dragNoteIndex = hitIdx;

        if (activeTool == ToolMode::Split) {
            // Double-click required to split or merge; single click selects cleanly without cutting.
            repaint();
            return;
        }

        pushUndo();
        dragInitNotes = src->detectedNotes;
        dragInitStartSample = b.startSample;
        dragInitEndSample = b.endSample;

        if (edge == -1 && (activeTool == ToolMode::Main || activeTool == ToolMode::Timing)) {
            dragKind = DragKind::NoteResizeLeft;
        } else if (edge == 1 && (activeTool == ToolMode::Main || activeTool == ToolMode::Timing)) {
            dragKind = DragKind::NoteResizeRight;
        } else if (activeTool == ToolMode::Modulation) { dragKind = DragKind::NoteMod; dragInitVal = b.modulationPct; }
        else if (activeTool == ToolMode::Drift) { dragKind = DragKind::NoteDrift; dragInitVal = b.driftPct; }
        else if (activeTool == ToolMode::Formant) { dragKind = DragKind::NoteFormant; dragInitVal = b.formantShift; }
        else if (activeTool == ToolMode::Amplitude || activeTool == ToolMode::Sibilant) { dragKind = DragKind::NoteAmp; dragInitVal = b.gainDb; }
        else if (activeTool == ToolMode::Attack) { dragKind = DragKind::NoteAttack; dragInitVal = b.attackPct; }
        else if (activeTool == ToolMode::Fade) { dragKind = DragKind::NoteFade; dragInitVal = b.transitionMs; }
        else if (activeTool == ToolMode::Timing) { dragKind = DragKind::NoteTiming; }
        else { dragKind = DragKind::NotePitch; dragInitVal = b.targetMidi; }
        lastAuditionMidi = b.targetMidi;
        holdAuditionPending = noteAuditionEnabled;
        holdAuditionPlaying = false;
        holdAuditionNoteIdx = hitIdx;
        holdAuditionTicks = 0;
        repaint();
        return;
    }

    // Empty background drag starts Marquee selection
    if (!e.mods.isShiftDown()) {
        selectedNoteIndices.clear();
        primarySelectedIndex = -1;
    }
    dragKind = DragKind::Marquee;
    repaint();
}

void ToneBlobAudioProcessorEditor::mouseDrag(const juce::MouseEvent& e) {
    dragCurrX = e.position.x;
    dragCurrY = e.position.y;

    if (paletteOpen) {
        if (e.position.getDistanceFrom(paletteDownPos) >= 5.0f) paletteDragged = true;
        hoveredPaletteIndex = hitTestPaletteIndex(e.position);
        repaint();
        return;
    }

    auto* src = getPrimaryARASource();
    if (!src || dragKind == DragKind::None) return;
    const auto plot = getEditorPlotBounds();
    const double sr = std::max(8000.0, src->getSampleRate());

    if (dragKind == DragKind::BlobScaleDrag) {
        const auto bs = getBlobSliderRect();
        const float trackTop = bs.getY() + 26.0f;
        const float trackBot = bs.getBottom() - 8.0f;
        const float frac = std::clamp((trackBot - e.position.y) / std::max(1.0f, trackBot - trackTop), 0.0f, 1.0f);
        blobScale = std::clamp(0.4f + frac * 2.0f, 0.4f, 2.4f);
        repaint();
        return;
    }

    if (dragKind == DragKind::ZoomDrag || dragKind == DragKind::CornerZoom) {
        const float dx = e.position.x - dragStartX;
        const float dy = dragStartY - e.position.y;
        if (dragKind == DragKind::ZoomDrag && std::hypot(dx, dy) < 4.0f) return;
        if (dragKind == DragKind::ZoomDrag) zoomDidDrag = true;

        double vs = 0.0, ve = 0.0;
        const bool hasVis = src->getVisibleTimeBounds(vs, ve) && ve > vs;
        const double minSec = hasVis ? std::max(0.0, vs - 0.5) : 0.0;
        const double maxSec = hasVis ? std::max(minSec + 2.0, ve + 0.5)
                                     : std::max(2.0, static_cast<double>(src->getSampleCount()) / sr);
        const double totalSec = std::max(2.0, maxSec - minSec);
        // Right drag zooms IN (smaller span), left drag zooms OUT (larger span)
        const double nextSpan = std::clamp(dragInitViewSpan * std::exp(-static_cast<double>(dx) * 0.008), 1.0, totalSec);
        const float initVSpan = std::max(4.0f, dragInitViewMaxMidi - dragInitViewMinMidi);
        const float nextVSpan = std::clamp(initVSpan * std::exp(-dy * 0.008f), 8.0f, kMaxMidiLimit - kMinMidiLimit);

        const double anchorFracX = (dragKind == DragKind::ZoomDrag)
            ? std::clamp(static_cast<double>(dragStartX - plot.getX()) / std::max(1.0, static_cast<double>(plot.getWidth())), 0.0, 1.0)
            : 0.5;
        const float anchorFracY = (dragKind == DragKind::ZoomDrag)
            ? std::clamp((plot.getBottom() - dragStartY) / std::max(1.0f, plot.getHeight()), 0.0f, 1.0f)
            : 0.5f;

        viewSpanSec = nextSpan;
        viewStartSec = std::clamp(zoomAnchorTime - anchorFracX * nextSpan, minSec, std::max(minSec, maxSec - nextSpan));
        viewMinMidi = std::clamp(zoomAnchorMidi - anchorFracY * nextVSpan, kMinMidiLimit, kMaxMidiLimit - nextVSpan);
        viewMaxMidi = viewMinMidi + nextVSpan;

        showDragTooltip = false;
        updateScrollBars();
        repaint();
        return;
    }

    if (dragKind == DragKind::Pan) {
        const double dxSec = (static_cast<double>(dragStartX - e.position.x) / std::max(1.0, static_cast<double>(plot.getWidth()))) * viewSpanSec;
        const float vSpan = viewMaxMidi - viewMinMidi;
        const float dyMidi = ((e.position.y - dragStartY) / std::max(1.0f, plot.getHeight())) * vSpan;
        viewStartSec = dragInitViewStart + dxSec;
        viewMinMidi = std::clamp(dragInitViewMinMidi + dyMidi, kMinMidiLimit, kMaxMidiLimit - vSpan);
        viewMaxMidi = viewMinMidi + vSpan;
        updateScrollBars();
        repaint();
        return;
    }

    if (dragKind == DragKind::Marquee) {
        const auto mq = juce::Rectangle<float>::leftTopRightBottom(
            std::min(dragStartX, dragCurrX), std::min(dragStartY, dragCurrY),
            std::max(dragStartX, dragCurrX), std::max(dragStartY, dragCurrY));
        selectedNoteIndices.clear();
        for (size_t i = 0; i < src->detectedNotes.size(); ++i) {
            const auto& n = src->detectedNotes[i];
            const float x1 = timeToScreenX(static_cast<double>(n.startSample) / sr, plot);
            const float x2 = timeToScreenX(static_cast<double>(n.endSample) / sr, plot);
            const float cy = midiToScreenY(n.targetMidi, plot);
            if (mq.intersects(juce::Rectangle<float>(x1, cy - 10.0f, std::max(6.0f, x2 - x1), 20.0f))) {
                selectedNoteIndices.insert(static_cast<int>(i));
                if (primarySelectedIndex < 0) primarySelectedIndex = static_cast<int>(i);
            }
        }
        repaint();
        return;
    }

    if (dragKind == DragKind::AppearanceSlider && activeAppearanceSlider >= 0) {
        const auto srRect = getAppearanceSliderRect(activeAppearanceSlider);
        const float mins[8] = { -40.0f, 50.0f, 0.0f, 0.0f, -180.0f, 60.0f, 60.0f, 30.0f };
        const float maxs[8] = { 40.0f, 160.0f, 360.0f, 100.0f, 180.0f, 140.0f, 160.0f, 160.0f };
        const float frac = std::clamp((e.position.x - (srRect.getX() + 5.0f)) / std::max(1.0f, srRect.getWidth() - 10.0f), 0.0f, 1.0f);
        const float val = mins[activeAppearanceSlider] + frac * (maxs[activeAppearanceSlider] - mins[activeAppearanceSlider]);
        if (activeAppearanceSlider == 0) bgBrightness = val;
        else if (activeAppearanceSlider == 1) bgContrast = val;
        else if (activeAppearanceSlider == 2) bgHue = val;
        else if (activeAppearanceSlider == 3) bgTint = val;
        else if (activeAppearanceSlider == 4) noteHue = val;
        else if (activeAppearanceSlider == 5) noteBrightness = val;
        else if (activeAppearanceSlider == 6) noteContrast = val;
        else noteSaturation = val;
        appearancePresetIdx = -1;
        repaint();
        return;
    }

    if (dragKind == DragKind::PitchSlider && activePitchSlider >= 0) {
        const auto srRect = getPitchSliderRect(activePitchSlider);
        const float frac = std::clamp((e.position.x - (srRect.getX() + 5.0f)) / std::max(1.0f, srRect.getWidth() - 10.0f), 0.0f, 1.0f);
        if (activePitchSlider == 0) pitchMacroCenter = frac * 100.0f;
        else pitchMacroDrift = frac * 100.0f;
        repaint();
        return;
    }

    if (dragKind == DragKind::LevelSlider && activeLevelSlider >= 0) {
        const auto srRect = getLevelSliderRect(activeLevelSlider);
        const float frac = std::clamp((e.position.x - (srRect.getX() + 5.0f)) / std::max(1.0f, srRect.getWidth() - 10.0f), 0.0f, 1.0f);
        if (activeLevelSlider == 0) lvlSoftBoostPct = frac * 100.0f;
        else if (activeLevelSlider == 1) lvlLoudCutPct = frac * 100.0f;
        else lvlSibilantDb = -18.0f + frac * 30.0f;
        repaint();
        return;
    }

    if (dragKind == DragKind::VibSlider && activeVibSlider >= 0) {
        const auto srRect = getVibSliderRect(activeVibSlider);
        const float frac = std::clamp((e.position.x - (srRect.getX() + 5.0f)) / std::max(1.0f, srRect.getWidth() - 10.0f), 0.0f, 1.0f);
        if (activeVibSlider == 0) vibDepthCents = frac * 120.0f;
        else if (activeVibSlider == 1) vibOnsetPct = frac * 85.0f;
        else if (activeVibSlider == 2) vibRateHz = 2.5f + frac * 6.5f;
        else if (activeVibSlider == 3) vibNaturalPct = frac * 100.0f;
        else if (activeVibSlider == 4) vibFadeInPct = 10.0f + frac * 90.0f;
        else if (activeVibSlider == 5) vibTailDropCents = -45.0f + frac * 90.0f;
        repaint();
        return;
    }

    if (dragKind == DragKind::DragCurveNode && draftCurveNoteIndex >= 0
        && static_cast<size_t>(draftCurveNoteIndex) < src->detectedNotes.size()
        && dragCurveNodeIndex >= 0 && static_cast<size_t>(dragCurveNodeIndex) < draftCurveNodes.size()) {
        auto& db = src->detectedNotes[static_cast<size_t>(draftCurveNoteIndex)];
        const float x1 = timeToScreenX(static_cast<double>(db.startSample) / sr, plot);
        const float x2 = timeToScreenX(static_cast<double>(db.endSample) / sr, plot);
        const float bw = std::max(10.0f, x2 - x1);
        const float rawT = std::clamp((e.position.x - x1) / bw, 0.0f, 1.0f);
        const float minT = (dragCurveNodeIndex > 0) ? draftCurveNodes[static_cast<size_t>(dragCurveNodeIndex - 1)].t + 0.015f : 0.0f;
        const float maxT = (static_cast<size_t>(dragCurveNodeIndex + 1) < draftCurveNodes.size())
            ? draftCurveNodes[static_cast<size_t>(dragCurveNodeIndex + 1)].t - 0.015f : 1.0f;
        const float clampedT = std::clamp(rawT, minT, std::max(minT, maxT));
        float offset = 0.0f;
        const bool isFine = e.mods.isAltDown();
        const bool isSnap = !isFine && e.mods.isShiftDown();
        if (isFine) {
            const float pxPerSemi = plot.getHeight() / std::max(1.0f, viewMaxMidi - viewMinMidi);
            const float deltaSemi = (dragStartY - e.position.y) / std::max(4.0f, pxPerSemi);
            offset = std::clamp(dragCurveNodeStartOffset + deltaSemi * 0.25f, -6.0f, 6.0f);
        } else {
            float rawMidi = screenYToMidi(e.position.y, plot);
            if (isSnap) {
                const auto params = audioProcessor.readPitchParams();
                rawMidi = snapToScale
                    ? toneblob::OfflinePitchEngine::snapToScale(rawMidi, params.keyRoot, params.scale)
                    : std::round(rawMidi);
            }
            offset = std::clamp(rawMidi - db.targetMidi, -6.0f, 6.0f);
        }
        draftCurveNodes[static_cast<size_t>(dragCurveNodeIndex)] = { clampedT, offset };
        db.customCurve = draftCurveNodes;
        showDragTooltip = true;
        const int cents = static_cast<int>(std::round(offset * 100.0f));
        dragTooltipText = formatMidiLabel(db.targetMidi + offset) + " (" + (cents >= 0 ? "+" : "") + juce::String(cents) + "c)"
            + (isFine ? " [Fine]" : (isSnap ? " [Snap]" : ""));
        repaint();
        return;
    }

    if (dragKind == DragKind::DrawCurve) {
        const float dx = e.position.x - dragStartX;
        const float dy = e.position.y - dragStartY;
        if (drawPendingAnchor && dragNoteIndex >= 0
            && static_cast<size_t>(dragNoteIndex) < src->detectedNotes.size()
            && !drawStrokeWorld.empty()) {
            if (std::abs(dx) < 8.0f && std::abs(dy) >= 5.0f) {
                // Vertical drag on a note -> create/update anchor node & bend smoothly (true Vovious behavior!)
                auto& note = src->detectedNotes[static_cast<size_t>(dragNoteIndex)];
                const double nStart = static_cast<double>(note.startSample) / sr;
                const double nEnd = static_cast<double>(note.endSample) / sr;
                const double nLen = std::max(0.01, nEnd - nStart);
                const float ct = std::clamp(static_cast<float>((drawStrokeWorld.front().timeSec - nStart) / nLen), 0.02f, 0.98f);
                const float co = std::clamp(drawStrokeWorld.front().midi - note.targetMidi, -6.0f, 6.0f);
                auto uneditedOffsetAt = [&](float tn) -> float {
                    auto copy = note;
                    copy.customCurve.clear();
                    return std::clamp(toneblob::OfflinePitchEngine::evaluateDisplayedMidi(copy, tn, sr, nullptr, nullptr) - note.targetMidi, -6.0f, 6.0f);
                };
                int anchorIdx = 1;
                if (draftCurveNoteIndex == dragNoteIndex && draftCurveNodes.size() >= 2) {
                    int nearIdx = -1;
                    for (size_t k = 0; k < draftCurveNodes.size(); ++k) {
                        if (std::abs(draftCurveNodes[k].t - ct) < 0.015f) { nearIdx = static_cast<int>(k); break; }
                    }
                    if (nearIdx >= 0) {
                        anchorIdx = nearIdx;
                        draftCurveNodes[static_cast<size_t>(nearIdx)].offset = co;
                    } else {
                        size_t insIdx = draftCurveNodes.size();
                        for (size_t k = 0; k < draftCurveNodes.size(); ++k) {
                            if (draftCurveNodes[k].t > ct) { insIdx = k; break; }
                        }
                        draftCurveNodes.insert(draftCurveNodes.begin() + static_cast<std::ptrdiff_t>(insIdx), { ct, co });
                        anchorIdx = static_cast<int>(insIdx);
                    }
                } else {
                    draftCurveBackup = note.customCurve;
                    draftCurveNoteIndex = dragNoteIndex;
                    draftCurveNodes = { { 0.0f, uneditedOffsetAt(0.0f) }, { ct, co }, { 1.0f, uneditedOffsetAt(1.0f) } };
                    anchorIdx = 1;
                }
                dragKind = DragKind::DragCurveNode;
                dragCurveNodeIndex = anchorIdx;
                dragCurveNodeStartOffset = co;
                drawPendingAnchor = false;
                drawStrokeWorld.clear();
                drawStroke.clear();
                selectedNoteIndices.clear();
                selectedNoteIndices.insert(dragNoteIndex);
                primarySelectedIndex = dragNoteIndex;

                float nextOff = co;
                const bool isFine = e.mods.isAltDown();
                const bool isSnap = !isFine && e.mods.isShiftDown();
                if (isFine) {
                    const float pxPerSemi = plot.getHeight() / std::max(1.0f, viewMaxMidi - viewMinMidi);
                    nextOff = std::clamp(co + ((dragStartY - e.position.y) / std::max(4.0f, pxPerSemi)) * 0.25f, -6.0f, 6.0f);
                } else {
                    float rawMidi = screenYToMidi(e.position.y, plot);
                    if (isSnap) {
                        const auto params = audioProcessor.readPitchParams();
                        rawMidi = snapToScale
                            ? toneblob::OfflinePitchEngine::snapToScale(rawMidi, params.keyRoot, params.scale)
                            : std::round(rawMidi);
                    }
                    nextOff = std::clamp(rawMidi - note.targetMidi, -6.0f, 6.0f);
                }
                draftCurveNodes[static_cast<size_t>(anchorIdx)].offset = nextOff;
                note.customCurve = draftCurveNodes;
                showDragTooltip = true;
                const int cents = static_cast<int>(std::round(nextOff * 100.0f));
                dragTooltipText = formatMidiLabel(note.targetMidi + nextOff) + " (" + (cents >= 0 ? "+" : "") + juce::String(cents) + "c)"
                    + (isFine ? " [Fine]" : (isSnap ? " [Snap]" : ""));
                repaint();
                return;
            }
            if (std::abs(dx) < 8.0f && std::abs(dy) < 5.0f) {
                return;
            }
            drawPendingAnchor = false;
        } else if (std::hypot(dx, dy) >= 5.0f) {
            drawPendingAnchor = false;
        }
        float m = std::clamp(screenYToMidi(e.position.y, plot), kMinMidiLimit, kMaxMidiLimit);
        const bool isSnap = e.mods.isShiftDown();
        if (isSnap) {
            const auto params = audioProcessor.readPitchParams();
            m = snapToScale
                ? toneblob::OfflinePitchEngine::snapToScale(m, params.keyRoot, params.scale)
                : std::round(m);
        }
        drawStrokeWorld.push_back({ std::max(0.0, screenXToTime(e.position.x, plot)), m });
        showDragTooltip = true;
        dragTooltipText = formatMidiLabel(m) + (isSnap ? " [Snap]" : "");
        repaint();
        return;
    }

    if (dragNoteIndex < 0 || static_cast<size_t>(dragNoteIndex) >= src->detectedNotes.size()) return;
    auto& b = src->detectedNotes[static_cast<size_t>(dragNoteIndex)];
    const float dy = dragStartY - e.position.y;
    const float dx = e.position.x - dragStartX;
    showDragTooltip = true;

    if (dragKind == DragKind::NotePitch) {
        const float pxPerSemi = plot.getHeight() / std::max(1.0f, viewMaxMidi - viewMinMidi);
        const float fine = e.mods.isAltDown() ? 0.25f : 1.0f;
        const float rawDelta = (dy / std::max(4.0f, pxPerSemi)) * fine;
        float nextMidi = std::clamp(dragInitVal + rawDelta, 32.0f, 92.0f);
        if (!e.mods.isAltDown()) {
            if (snapToScale) {
                const auto params = audioProcessor.readPitchParams();
                nextMidi = toneblob::OfflinePitchEngine::snapToScale(nextMidi, params.keyRoot, params.scale);
            } else {
                // Scale Lock OFF: snap cleanly to chromatic semitones (hold Alt for free micro-pitch)
                nextMidi = std::round(nextMidi);
            }
        }
        const float shift = nextMidi - dragInitVal;
        for (int idx : selectedNoteIndices) {
            if (idx >= 0 && static_cast<size_t>(idx) < src->detectedNotes.size() && static_cast<size_t>(idx) < dragInitNotes.size()) {
                src->detectedNotes[static_cast<size_t>(idx)].targetMidi = std::clamp(dragInitNotes[static_cast<size_t>(idx)].targetMidi + shift, 32.0f, 92.0f);
            }
        }
        dragTooltipText = formatMidiLabel(b.targetMidi);
        if (holdAuditionPlaying && std::abs(b.targetMidi - lastAuditionMidi) >= 0.45f) {
            lastAuditionMidi = b.targetMidi;
            auditionNoteAt(dragNoteIndex);
        }
    } else if (dragKind == DragKind::NoteMod) {
        b.modulationPct = std::clamp(dragInitVal + dy * 1.4f, 0.0f, 200.0f);
        dragTooltipText = "Mod " + juce::String(static_cast<int>(std::round(b.modulationPct))) + "%";
    } else if (dragKind == DragKind::NoteDrift) {
        b.driftPct = std::clamp(dragInitVal + dy * 1.4f, 0.0f, 200.0f);
        dragTooltipText = "Drift " + juce::String(static_cast<int>(std::round(b.driftPct))) + "%";
    } else if (dragKind == DragKind::NoteFormant) {
        b.formantShift = std::clamp(dragInitVal + dy * 0.10f, -12.0f, 12.0f);
        dragTooltipText = "Formant " + juce::String(b.formantShift >= 0.0f ? "+" : "") + juce::String(b.formantShift, 1) + "st";
    } else if (dragKind == DragKind::NoteAmp) {
        b.gainDb = std::clamp(dragInitVal + dy * 0.15f, -18.0f, 12.0f);
        dragTooltipText = juce::String(b.gainDb >= 0.0f ? "+" : "") + juce::String(b.gainDb, 1) + " dB";
    } else if (dragKind == DragKind::NoteAttack) {
        b.attackPct = std::clamp(dragInitVal + dy * 1.2f, 0.0f, 200.0f);
        dragTooltipText = "Attack " + juce::String(static_cast<int>(std::round(b.attackPct))) + "%";
    } else if (dragKind == DragKind::NoteFade) {
        b.transitionMs = std::clamp(dragInitVal + dy * 0.8f, 5.0f, 180.0f);
        dragTooltipText = "Fade " + juce::String(static_cast<int>(std::round(b.transitionMs))) + "ms";
    } else if (dragKind == DragKind::NoteTiming) {
        const double dSec = (static_cast<double>(dx) / std::max(1.0, static_cast<double>(plot.getWidth()))) * viewSpanSec;
        const int64_t dSamp = static_cast<int64_t>(dSec * sr);
        const int64_t minDur = std::max<int64_t>(256, static_cast<int64_t>(0.05 * sr));
        const int64_t noteDur = std::max(minDur, dragInitEndSample - dragInitStartSample);
        int64_t newStart = std::max<int64_t>(0, dragInitStartSample + dSamp);
        int64_t newEnd = newStart + noteDur;

        // Restore ONLY immediately adjacent neighbors to their initial drag snapshot before clamping
        const bool hasPrev = (dragNoteIndex > 0 && static_cast<size_t>(dragNoteIndex - 1) < dragInitNotes.size());
        const bool hasNext = (static_cast<size_t>(dragNoteIndex + 1) < src->detectedNotes.size()
                              && static_cast<size_t>(dragNoteIndex + 1) < dragInitNotes.size());
        if (hasPrev) src->detectedNotes[static_cast<size_t>(dragNoteIndex - 1)].endSample = dragInitNotes[static_cast<size_t>(dragNoteIndex - 1)].endSample;
        if (hasNext) src->detectedNotes[static_cast<size_t>(dragNoteIndex + 1)].startSample = dragInitNotes[static_cast<size_t>(dragNoteIndex + 1)].startSample;

        // Push/compress ONLY the immediately adjacent neighbor (never shifts the whole line!)
        if (hasPrev) {
            auto& prev = src->detectedNotes[static_cast<size_t>(dragNoteIndex - 1)];
            const auto& prevInit = dragInitNotes[static_cast<size_t>(dragNoteIndex - 1)];
            const int64_t prevMinEnd = prev.startSample + minDur;
            if (newStart < prevInit.endSample) {
                if (newStart < prevMinEnd) {
                    newStart = prevMinEnd;
                    newEnd = newStart + noteDur;
                }
                prev.endSample = newStart;
            }
        }
        if (hasNext) {
            auto& next = src->detectedNotes[static_cast<size_t>(dragNoteIndex + 1)];
            const auto& nextInit = dragInitNotes[static_cast<size_t>(dragNoteIndex + 1)];
            const int64_t nextMaxStart = next.endSample - minDur;
            if (newEnd > nextInit.startSample) {
                if (newEnd > nextMaxStart) {
                    newEnd = nextMaxStart;
                    newStart = std::max<int64_t>(0, newEnd - noteDur);
                }
                next.startSample = newEnd;
            }
        }
        b.startSample = newStart;
        b.endSample = std::max<int64_t>(newStart + minDur, newEnd);
        const double actualMs = (static_cast<double>(b.startSample - dragInitStartSample) / sr) * 1000.0;
        dragTooltipText = juce::String(actualMs >= 0.0 ? "+" : "") + juce::String(actualMs, 0) + "ms";
    } else if (dragKind == DragKind::NoteResizeLeft) {
        const double dSec = (static_cast<double>(dx) / std::max(1.0, static_cast<double>(plot.getWidth()))) * viewSpanSec;
        const int64_t minDur = std::max<int64_t>(256, static_cast<int64_t>(sr * 0.04));
        int64_t minStart = 0;
        const bool hasPrev = (dragNoteIndex > 0 && static_cast<size_t>(dragNoteIndex - 1) < dragInitNotes.size());
        if (hasPrev) minStart = dragInitNotes[static_cast<size_t>(dragNoteIndex - 1)].startSample + minDur;
        const int64_t newStart = std::clamp(dragInitStartSample + static_cast<int64_t>(dSec * sr),
                                            minStart, std::max(minStart, b.endSample - minDur));
        b.startSample = newStart;
        if (hasPrev) {
            auto& prev = src->detectedNotes[static_cast<size_t>(dragNoteIndex - 1)];
            const auto& prevInit = dragInitNotes[static_cast<size_t>(dragNoteIndex - 1)];
            prev.endSample = (newStart < prevInit.endSample) ? newStart : prevInit.endSample;
        }
        dragTooltipText = "Start";
    } else if (dragKind == DragKind::NoteResizeRight) {
        const double dSec = (static_cast<double>(dx) / std::max(1.0, static_cast<double>(plot.getWidth()))) * viewSpanSec;
        const int64_t minDur = std::max<int64_t>(256, static_cast<int64_t>(sr * 0.04));
        const bool hasNext = (static_cast<size_t>(dragNoteIndex + 1) < src->detectedNotes.size()
                              && static_cast<size_t>(dragNoteIndex + 1) < dragInitNotes.size());
        int64_t newEnd = std::max<int64_t>(b.startSample + minDur, dragInitEndSample + static_cast<int64_t>(dSec * sr));
        if (hasNext) {
            auto& next = src->detectedNotes[static_cast<size_t>(dragNoteIndex + 1)];
            const auto& nextInit = dragInitNotes[static_cast<size_t>(dragNoteIndex + 1)];
            const int64_t maxEnd = std::max<int64_t>(b.startSample + minDur, nextInit.endSample - minDur);
            newEnd = std::min(newEnd, maxEnd);
            next.startSample = (newEnd > nextInit.startSample) ? newEnd : nextInit.startSample;
        }
        b.endSample = newEnd;
        dragTooltipText = "End";
    } else if (dragKind == DragKind::Transition) {
        b.transitionSmoothPct = std::clamp(dragInitVal + dy * 0.8f, 0.0f, 100.0f);
        dragTooltipText = "Smooth " + juce::String(static_cast<int>(std::round(b.transitionSmoothPct))) + "%";
    }

    syncNotesToAudio();
    repaint();
}

void ToneBlobAudioProcessorEditor::mouseUp(const juce::MouseEvent& e) {
    // Cancel hold-to-audition and cut note audition audio immediately on release
    holdAuditionPending = false;
    holdAuditionTicks = 0;
    if (holdAuditionPlaying) {
        holdAuditionPlaying = false;
        if (auto* srcAud = getPrimaryARASource()) srcAud->stopAudition();
    }

    if (paletteOpen) {
        if (paletteDragged) activeTool = hitTestPalette(e.position);
        else activeTool = ToolMode::Main;
        paletteOpen = false;
        paletteDragged = false;
        hoveredPaletteIndex = -1;
        if (activeTool != ToolMode::Main) {
            voviousNoteIndex = -1;
            hoveredVoviousHandle = VoviousHandle::None;
        }
        if (activeTool != ToolMode::Draw && draftCurveNoteIndex >= 0) commitDraftCurve();
        setMouseCursor(getActiveToolCursor());
        repaint();
        return;
    }

    if (dragKind == DragKind::AppearanceSlider) {
        activeAppearanceSlider = -1;
        dragKind = DragKind::None;
        saveSettings();
        repaint();
        return;
    }

    if (dragKind == DragKind::PitchSlider) {
        activePitchSlider = -1;
        dragKind = DragKind::None;
        repaint();
        return;
    }

    if (dragKind == DragKind::LevelSlider) {
        activeLevelSlider = -1;
        dragKind = DragKind::None;
        repaint();
        return;
    }

    if (dragKind == DragKind::VibSlider) {
        activeVibSlider = -1;
        dragKind = DragKind::None;
        repaint();
        return;
    }

    if (dragKind == DragKind::DragCurveNode) {
        dragCurveNodeIndex = -1;
        dragKind = DragKind::None;
        dragNoteIndex = -1;
        showDragTooltip = false;
        syncNotesToAudio();
        repaint();
        return;
    }

    if (dragKind == DragKind::DrawCurve && drawPendingAnchor && dragNoteIndex >= 0) {
        // Short-click on a note in Draw mode -> Vovious anchor point preserving unedited contour endpoints!
        if (auto* src = getPrimaryARASource()) {
            if (static_cast<size_t>(dragNoteIndex) < src->detectedNotes.size() && !drawStrokeWorld.empty()) {
                const double sr = std::max(8000.0, src->getSampleRate());
                auto& note = src->detectedNotes[static_cast<size_t>(dragNoteIndex)];
                const double nStart = static_cast<double>(note.startSample) / sr;
                const double nEnd = static_cast<double>(note.endSample) / sr;
                const double nLen = std::max(0.01, nEnd - nStart);
                const float ct = std::clamp(static_cast<float>((drawStrokeWorld.front().timeSec - nStart) / nLen), 0.02f, 0.98f);
                const float co = std::clamp(drawStrokeWorld.front().midi - note.targetMidi, -6.0f, 6.0f);
                auto uneditedOffsetAt = [&](float tn) -> float {
                    auto copy = note;
                    copy.customCurve.clear();
                    return std::clamp(toneblob::OfflinePitchEngine::evaluateDisplayedMidi(copy, tn, sr, nullptr, nullptr) - note.targetMidi, -6.0f, 6.0f);
                };
                if (draftCurveNoteIndex == dragNoteIndex && draftCurveNodes.size() >= 2) {
                    int nearIdx = -1;
                    for (size_t k = 0; k < draftCurveNodes.size(); ++k) {
                        if (std::abs(draftCurveNodes[k].t - ct) < 0.015f) { nearIdx = static_cast<int>(k); break; }
                    }
                    if (nearIdx >= 0) {
                        draftCurveNodes[static_cast<size_t>(nearIdx)].offset = co;
                    } else {
                        size_t insIdx = draftCurveNodes.size();
                        for (size_t k = 0; k < draftCurveNodes.size(); ++k) {
                            if (draftCurveNodes[k].t > ct) { insIdx = k; break; }
                        }
                        draftCurveNodes.insert(draftCurveNodes.begin() + static_cast<std::ptrdiff_t>(insIdx), { ct, co });
                    }
                } else {
                    draftCurveBackup = note.customCurve;
                    draftCurveNoteIndex = dragNoteIndex;
                    draftCurveNodes = { { 0.0f, uneditedOffsetAt(0.0f) }, { ct, co }, { 1.0f, uneditedOffsetAt(1.0f) } };
                }
                note.customCurve = draftCurveNodes;
                selectedNoteIndices.clear();
                selectedNoteIndices.insert(dragNoteIndex);
                primarySelectedIndex = dragNoteIndex;
                syncNotesToAudio();
            }
        }
        drawPendingAnchor = false;
        drawStrokeWorld.clear();
        drawStroke.clear();
    } else if (dragKind == DragKind::DrawCurve && drawStrokeWorld.size() >= 2) {
        if (auto* src = getPrimaryARASource()) {
            const double sr = std::max(8000.0, src->getSampleRate());
            auto sorted = drawStrokeWorld;
            std::sort(sorted.begin(), sorted.end(), [](const auto& a, const auto& b) { return a.timeSec < b.timeSec; });
            const double strokeMinT = sorted.front().timeSec;
            const double strokeMaxT = sorted.back().timeSec;

            auto sampleMidiAt = [&](double tSec) -> float {
                if (tSec <= sorted.front().timeSec) return sorted.front().midi;
                if (tSec >= sorted.back().timeSec) return sorted.back().midi;
                for (size_t k = 0; k + 1 < sorted.size(); ++k) {
                    if (tSec >= sorted[k].timeSec && tSec <= sorted[k + 1].timeSec) {
                        const double span = std::max(1e-6, sorted[k + 1].timeSec - sorted[k].timeSec);
                        const float frac = static_cast<float>((tSec - sorted[k].timeSec) / span);
                        return sorted[k].midi + (sorted[k + 1].midi - sorted[k].midi) * frac;
                    }
                }
                return sorted.back().midi;
            };

            std::vector<std::pair<int, std::vector<toneblob::CurveNode>>> touched;
            for (size_t ni = 0; ni < src->detectedNotes.size(); ++ni) {
                const auto& note = src->detectedNotes[ni];
                const double nStart = static_cast<double>(note.startSample) / sr;
                const double nEnd = static_cast<double>(note.endSample) / sr;
                const double nLen = std::max(0.01, nEnd - nStart);
                if (strokeMaxT < nStart || strokeMinT > nEnd) continue;

                const double ovStart = std::max(nStart, strokeMinT);
                const double ovEnd = std::min(nEnd, strokeMaxT);
                if (ovEnd - ovStart < 0.008) continue;

                std::vector<toneblob::CurveNode> raw;
                const int samples = std::clamp(static_cast<int>((ovEnd - ovStart) / 0.006) + 2, 4, 160);
                for (int s = 0; s < samples; ++s) {
                    const double u = static_cast<double>(s) / static_cast<double>(samples - 1);
                    const double ts = ovStart + (ovEnd - ovStart) * u;
                    const float tn = std::clamp(static_cast<float>((ts - nStart) / nLen), 0.0f, 1.0f);
                    const float off = std::clamp(sampleMidiAt(ts) - note.targetMidi, -6.0f, 6.0f);
                    raw.push_back({ tn, off });
                }
                auto simplified = simplifyCurveToVoviousNodes(raw);
                if (simplified.size() >= 2) {
                    auto uneditedOffsetAt = [&](float tn) -> float {
                        auto copy = note;
                        copy.customCurve.clear();
                        return std::clamp(toneblob::OfflinePitchEngine::evaluateDisplayedMidi(copy, tn, sr, nullptr, nullptr) - note.targetMidi, -6.0f, 6.0f);
                    };
                    if (simplified.front().t > 0.05f) {
                        const float et = std::clamp(simplified.front().t - 0.04f, 0.0f, simplified.front().t - 0.01f);
                        simplified.insert(simplified.begin(), { et, uneditedOffsetAt(et) });
                    }
                    if (simplified.back().t < 0.95f) {
                        const float xt = std::clamp(simplified.back().t + 0.04f, simplified.back().t + 0.01f, 1.0f);
                        simplified.push_back({ xt, uneditedOffsetAt(xt) });
                    }
                    touched.emplace_back(static_cast<int>(ni), std::move(simplified));
                }
            }

            if (touched.size() == 1) {
                const int ni = touched[0].first;
                auto& note = src->detectedNotes[static_cast<size_t>(ni)];
                draftCurveBackup = note.customCurve;
                draftCurveNodes = std::move(touched[0].second);
                draftCurveNoteIndex = ni;
                note.customCurve = draftCurveNodes;
                selectedNoteIndices.clear();
                selectedNoteIndices.insert(ni);
                primarySelectedIndex = ni;
                syncNotesToAudio();
            } else if (touched.size() > 1) {
                for (auto& item : touched) {
                    src->detectedNotes[static_cast<size_t>(item.first)].customCurve = std::move(item.second);
                }
                syncNotesToAudio();
            } else if (!undoStack.empty()) {
                undoStack.pop_back();
            }
        }
        drawPendingAnchor = false;
        drawStrokeWorld.clear();
        drawStroke.clear();
    } else if (dragKind == DragKind::DrawCurve) {
        if (!undoStack.empty()) undoStack.pop_back();
        drawPendingAnchor = false;
        drawStrokeWorld.clear();
        drawStroke.clear();
    }

    if (dragKind == DragKind::ZoomDrag && !zoomDidDrag) {
        if (auto* src = getPrimaryARASource()) {
            const auto plot = getEditorPlotBounds();
            const double sr = std::max(8000.0, src->getSampleRate());
            double vs = 0.0, ve = 0.0;
            const bool hasVis = src->getVisibleTimeBounds(vs, ve) && ve > vs;
            const double minSec = hasVis ? std::max(0.0, vs - 0.5) : 0.0;
            const double maxSec = hasVis ? std::max(minSec + 2.0, ve + 0.5)
                                         : std::max(2.0, static_cast<double>(src->getSampleCount()) / sr);
            const double totalSec = std::max(2.0, maxSec - minSec);
            const double factorX = zoomAltDown ? 1.32 : 0.74;
            const float factorY = zoomAltDown ? 1.15f : 0.87f;
            const double nextSpan = std::clamp(dragInitViewSpan * factorX, 1.0, totalSec);
            const float initVSpan = std::max(4.0f, dragInitViewMaxMidi - dragInitViewMinMidi);
            const float nextVSpan = std::clamp(initVSpan * factorY, 8.0f, kMaxMidiLimit - kMinMidiLimit);
            const double anchorFracX = std::clamp(static_cast<double>(dragStartX - plot.getX()) / std::max(1.0, static_cast<double>(plot.getWidth())), 0.0, 1.0);
            const float anchorFracY = std::clamp((plot.getBottom() - dragStartY) / std::max(1.0f, plot.getHeight()), 0.0f, 1.0f);
            viewSpanSec = nextSpan;
            viewStartSec = std::clamp(zoomAnchorTime - anchorFracX * nextSpan, minSec, std::max(minSec, maxSec - nextSpan));
            viewMinMidi = std::clamp(zoomAnchorMidi - anchorFracY * nextVSpan, kMinMidiLimit, kMaxMidiLimit - nextVSpan);
            viewMaxMidi = viewMinMidi + nextVSpan;
            updateScrollBars();
        }
    }

    dragKind = DragKind::None;
    dragNoteIndex = -1;
    activeVoviousHandle = VoviousHandle::None;
    dragInitNotes.clear();
    zoomDidDrag = false;
    showDragTooltip = false;
    setMouseCursor(getActiveToolCursor());
    repaint();
}

void ToneBlobAudioProcessorEditor::mouseDoubleClick(const juce::MouseEvent& e) {
    grabKeyboardFocus();
    if (vibPanelOpen && getVibPanelBounds().contains(e.position)) return;
    if (pitchPanelOpen && getPitchPanelBounds().contains(e.position)) return;
    if (levelPanelOpen && getLevelPanelBounds().contains(e.position)) return;
    if (shortcutsPanelOpen && getShortcutsPanelBounds().contains(e.position)) return;
    if (appearancePanelOpen && getAppearancePanelBounds().contains(e.position)) return;
    if (getBlobSliderRect().contains(e.position)) {
        blobScale = 1.0f;
        repaint();
        return;
    }
    if (getCornerZoomRect().contains(e.position)) {
        fitViewToClip();
        repaint();
        return;
    }
    auto* src = getPrimaryARASource();
    if (!src) return;
    const auto plot = getEditorPlotBounds();
    if (activeTool == ToolMode::Zoom && plot.contains(e.position)) {
        fitViewToClip();
        repaint();
        return;
    }
    const double sr = std::max(8000.0, src->getSampleRate());
    const auto params = audioProcessor.readPitchParams();

    // Split tool: double-click seam to merge OR double-click inside a note to split (never snaps pitch!)
    if (activeTool == ToolMode::Split && plot.contains(e.position)) {
        float smX = -1.0f, smY = 0.0f;
        const int mergeLeft = findAdjacentSeamAt(e.position, src->detectedNotes, plot, sr, smX, smY);
        if (mergeLeft >= 0) {
            mergeAdjacentNotes(mergeLeft);
            return;
        }
        int splitEdge = 0;
        const int hitIdx = hitTestNoteAt(e.position, src->detectedNotes, plot, sr, splitEdge);
        if (hitIdx >= 0 && static_cast<size_t>(hitIdx) < src->detectedNotes.size()) {
            auto& b = src->detectedNotes[static_cast<size_t>(hitIdx)];
            if (b.endSample - b.startSample < static_cast<int64_t>(sr * 0.04)) return;
            const float x1 = timeToScreenX(static_cast<double>(b.startSample) / sr, plot);
            const float x2 = timeToScreenX(static_cast<double>(b.endSample) / sr, plot);
            const float frac = std::clamp((e.position.x - x1) / std::max(1.0f, x2 - x1), 0.10f, 0.90f);
            pushUndo();

            auto sampleVec = [](const std::vector<float>& v, float t, float fallback) -> float {
                if (v.empty()) return fallback;
                if (v.size() == 1) return v[0];
                const float f = std::clamp(t, 0.0f, 1.0f) * static_cast<float>(v.size() - 1);
                const size_t i0 = static_cast<size_t>(f);
                const size_t i1 = std::min(v.size() - 1, i0 + 1);
                const float u = f - static_cast<float>(i0);
                return v[i0] * (1.0f - u) + v[i1] * u;
            };
            auto sliceVec = [&](const std::vector<float>& v, float t0, float t1, int outCount, float fallback) {
                std::vector<float> out(static_cast<size_t>(outCount));
                for (int k = 0; k < outCount; ++k) {
                    const float u = outCount > 1 ? static_cast<float>(k) / static_cast<float>(outCount - 1) : 0.0f;
                    out[static_cast<size_t>(k)] = sampleVec(v, t0 + (t1 - t0) * u, fallback);
                }
                return out;
            };

            const int64_t splitSample = b.startSample + static_cast<int64_t>(static_cast<double>(b.endSample - b.startSample) * frac);
            const int64_t origSplit = b.origStartSample + static_cast<int64_t>(static_cast<double>(b.origEndSample - b.origStartSample) * frac);

            const int leftPeakN = std::clamp(static_cast<int>(std::round(static_cast<float>(std::max<size_t>(16, b.envPeaks.size())) * frac)), 16, 48);
            const int rightPeakN = std::clamp(static_cast<int>(std::round(static_cast<float>(std::max<size_t>(16, b.envPeaks.size())) * (1.0f - frac))), 16, 48);
            const int leftContN = std::clamp(static_cast<int>(std::round(static_cast<float>(std::max<size_t>(16, b.contour.size())) * frac)), 12, 200);
            const int rightContN = std::clamp(static_cast<int>(std::round(static_cast<float>(std::max<size_t>(16, b.contour.size())) * (1.0f - frac))), 12, 200);

            const auto origPeaks = b.envPeaks;
            const auto origContour = b.contour;
            const auto leftPeaks = sliceVec(origPeaks, 0.0f, frac, leftPeakN, 0.6f);
            const auto rightPeaks = sliceVec(origPeaks, frac, 1.0f, rightPeakN, 0.6f);
            auto leftCont = sliceVec(origContour, 0.0f, frac, leftContN, 0.0f);
            auto rightCont = sliceVec(origContour, frac, 1.0f, rightContN, 0.0f);

            auto meanOf = [](const std::vector<float>& v) -> float {
                if (v.empty()) return 0.0f;
                float s = 0.0f;
                for (float x : v) s += x;
                return s / static_cast<float>(v.size());
            };
            const float leftAvg = meanOf(leftCont);
            const float rightAvg = meanOf(rightCont);
            for (float& v : leftCont) v = std::clamp(v - leftAvg, -6.0f, 6.0f);
            for (float& v : rightCont) v = std::clamp(v - rightAvg, -6.0f, 6.0f);

            auto sliceCurveHalf = [](const std::vector<toneblob::CurveNode>& srcCurve, float t0, float t1, float shiftOff) {
                std::vector<toneblob::CurveNode> out;
                if (srcCurve.size() < 2) return out;
                const float span = std::max(0.01f, t1 - t0);
                bool h0 = false, h1 = false;
                const float v0 = toneblob::OfflinePitchEngine::evaluateCustomCurve(srcCurve, t0, h0);
                const float v1 = toneblob::OfflinePitchEngine::evaluateCustomCurve(srcCurve, t1, h1);
                if (h0) out.push_back({ 0.0f, std::clamp(v0 - shiftOff, -6.0f, 6.0f) });
                for (const auto& nd : srcCurve) {
                    if (nd.t <= t0 + 0.005f || nd.t >= t1 - 0.005f) continue;
                    out.push_back({ std::clamp((nd.t - t0) / span, 0.0f, 1.0f), std::clamp(nd.offset - shiftOff, -6.0f, 6.0f) });
                }
                if (h1) out.push_back({ 1.0f, std::clamp(v1 - shiftOff, -6.0f, 6.0f) });
                std::sort(out.begin(), out.end(), [](const auto& x, const auto& y) { return x.t < y.t; });
                return out.size() >= 2 ? out : std::vector<toneblob::CurveNode>{};
            };
            const auto origCurve = b.customCurve;

            toneblob::NoteBlob right = b;
            b.endSample = splitSample;
            b.origEndSample = origSplit;
            b.origMidi += leftAvg;
            b.targetMidi += leftAvg;
            b.envPeaks = leftPeaks;
            b.contour = std::move(leftCont);
            b.customCurve = sliceCurveHalf(origCurve, 0.0f, frac, leftAvg);

            right.startSample = splitSample;
            right.origStartSample = origSplit;
            right.origMidi += rightAvg;
            right.targetMidi += rightAvg;
            right.envPeaks = rightPeaks;
            right.contour = std::move(rightCont);
            right.customCurve = sliceCurveHalf(origCurve, frac, 1.0f, rightAvg);

            src->detectedNotes.insert(src->detectedNotes.begin() + hitIdx + 1, right);
            selectedNoteIndices.clear();
            selectedNoteIndices.insert(hitIdx);
            primarySelectedIndex = hitIdx;
            draftCurveNoteIndex = -1;
            draftCurveNodes.clear();
            draftCurveBackup.clear();
            dragCurveNodeIndex = -1;
            hoveredCurveNodeIndex = -1;
            hoveredCurveInsertNote = -1;
            hoveredDraftBtn = 0;
            voviousNoteIndex = -1;
            hoveredVoviousHandle = VoviousHandle::None;
            syncNotesToAudio();
            repaint();
        }
        return;
    }

    // In Draw tool: double-click hollow node to delete (>2 nodes) OR double-click near curve to insert node!
    if (activeTool == ToolMode::Draw && plot.contains(e.position)) {
        if (draftCurveNoteIndex >= 0 && static_cast<size_t>(draftCurveNoteIndex) < src->detectedNotes.size()) {
            auto& db = src->detectedNotes[static_cast<size_t>(draftCurveNoteIndex)];
            const float x1 = timeToScreenX(static_cast<double>(db.startSample) / sr, plot);
            const float x2 = timeToScreenX(static_cast<double>(db.endSample) / sr, plot);
            const float bw = std::max(10.0f, x2 - x1);
            // Delete node (clears entire curve if <= 2 remain!)
            for (size_t k = 0; k < draftCurveNodes.size(); ++k) {
                const float px = x1 + draftCurveNodes[k].t * bw;
                const float py = midiToScreenY(db.targetMidi + draftCurveNodes[k].offset, plot);
                if (e.position.getDistanceFrom({ px, py }) <= 9.5f) {
                    if (draftCurveNodes.size() > 2) {
                        draftCurveNodes.erase(draftCurveNodes.begin() + static_cast<std::ptrdiff_t>(k));
                        db.customCurve = draftCurveNodes;
                    } else {
                        db.customCurve.clear();
                        draftCurveNoteIndex = -1;
                        draftCurveNodes.clear();
                        draftCurveBackup.clear();
                        dragCurveNodeIndex = -1;
                        hoveredCurveNodeIndex = -1;
                    }
                    syncNotesToAudio();
                    repaint();
                    return;
                }
            }
            // Insert node near cosine-eased curve segment (matching live hover preview & single-click insert)
            if (draftCurveNodes.size() >= 2 && e.position.x >= x1 && e.position.x <= x2) {
                const float tn = std::clamp((e.position.x - x1) / bw, 0.0f, 1.0f);
                bool hit = false;
                const float off = toneblob::OfflinePitchEngine::evaluateCustomCurve(draftCurveNodes, tn, hit);
                if (hit) {
                    const float cy = midiToScreenY(db.targetMidi + off, plot);
                    if (std::abs(e.position.y - cy) <= 10.0f) {
                        int nearIdx = -1;
                        for (size_t k = 0; k < draftCurveNodes.size(); ++k) {
                            if (std::abs(draftCurveNodes[k].t - tn) < 0.015f) { nearIdx = static_cast<int>(k); break; }
                        }
                        if (nearIdx >= 0) {
                            draftCurveNodes[static_cast<size_t>(nearIdx)].offset = std::clamp(screenYToMidi(e.position.y, plot) - db.targetMidi, -6.0f, 6.0f);
                        } else {
                            size_t insIdx = draftCurveNodes.size();
                            for (size_t k = 0; k < draftCurveNodes.size(); ++k) {
                                if (draftCurveNodes[k].t > tn) { insIdx = k; break; }
                            }
                            draftCurveNodes.insert(draftCurveNodes.begin() + static_cast<std::ptrdiff_t>(insIdx), { tn, std::clamp(off, -6.0f, 6.0f) });
                        }
                        db.customCurve = draftCurveNodes;
                        hoveredCurveInsertNote = -1;
                        syncNotesToAudio();
                        repaint();
                        return;
                    }
                }
            }
        }
        return; // Never fall through to accidental scale-snap while in Draw mode!
    }

    // (Split tool cut & merge are both handled above via mergeAdjacentNotes / sliceCurveHalf.)

    int edge = 0;
    const int hitIdx = hitTestNoteAt(e.position, src->detectedNotes, plot, sr, edge);
    if (hitIdx >= 0) {
        pushUndo();
        auto& b = src->detectedNotes[static_cast<size_t>(hitIdx)];
        b.targetMidi = snapToScale
            ? toneblob::OfflinePitchEngine::snapToScale(b.origMidi, params.keyRoot, params.scale)
            : std::round(b.origMidi);
        selectedNoteIndices.clear();
        selectedNoteIndices.insert(hitIdx);
        primarySelectedIndex = hitIdx;
        syncNotesToAudio();
        auditionNoteAt(hitIdx);
        repaint();
        return;
    }

    // Double-click ANYWHERE (empty space, before clip, OR past clip end): move playbar & toggle independent playback!
    if (plot.contains(e.position)) {
        const double clickSec = std::max(0.0, screenXToTime(e.position.x, plot));
        const int64_t startSamp = static_cast<int64_t>(clickSec * sr);
        if (editorIsPlaying) {
            stopEditorPlayback();
            editorPlayheadSample = startSamp;
            repaint();
        } else {
            startEditorPlaybackFrom(startSamp);
        }
    }
}

void ToneBlobAudioProcessorEditor::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) {
    if (e.mods.isCommandDown() || e.mods.isCtrlDown()) {
        const auto plot = getEditorPlotBounds();
        if (e.mods.isAltDown()) {
            const float anchorM = screenYToMidi(std::clamp(e.position.y, plot.getY(), plot.getBottom()), plot);
            const float anchorFracY = std::clamp((plot.getBottom() - e.position.y) / std::max(1.0f, plot.getHeight()), 0.0f, 1.0f);
            const float nextVSpan = std::clamp((viewMaxMidi - viewMinMidi) * (wheel.deltaY > 0.0f ? 0.85f : 1.18f), 8.0f, kMaxMidiLimit - kMinMidiLimit);
            viewMinMidi = std::clamp(anchorM - anchorFracY * nextVSpan, kMinMidiLimit, kMaxMidiLimit - nextVSpan);
            viewMaxMidi = viewMinMidi + nextVSpan;
        } else {
            double minSec = 0.0, maxSec = 120.0;
            if (auto* src = getPrimaryARASource()) {
                double vs = 0.0, ve = 0.0;
                if (src->getVisibleTimeBounds(vs, ve) && ve > vs) {
                    minSec = std::max(0.0, vs - 0.5);
                    maxSec = std::max(minSec + 2.0, ve + 0.5);
                } else {
                    maxSec = std::max(2.0, static_cast<double>(src->getSampleCount()) / std::max(8000.0, src->getSampleRate()));
                }
            }
            const double totalSec = std::max(2.0, maxSec - minSec);
            const double anchorT = std::max(minSec, screenXToTime(std::clamp(e.position.x, plot.getX(), plot.getRight()), plot));
            const double anchorFracX = std::clamp(static_cast<double>(e.position.x - plot.getX()) / std::max(1.0, static_cast<double>(plot.getWidth())), 0.0, 1.0);
            const double nextSpan = std::clamp(viewSpanSec * (wheel.deltaY > 0.0f ? 0.80 : 1.25), 1.0, totalSec);
            viewSpanSec = nextSpan;
            viewStartSec = std::clamp(anchorT - anchorFracX * nextSpan, minSec, std::max(minSec, maxSec - nextSpan));
        }
    } else if (e.mods.isShiftDown() || std::abs(wheel.deltaX) > std::abs(wheel.deltaY)) {
        const float d = std::abs(wheel.deltaX) > std::abs(wheel.deltaY) ? -wheel.deltaX : -wheel.deltaY;
        viewStartSec += d * viewSpanSec * 0.45;
    } else {
        const float vSpan = viewMaxMidi - viewMinMidi;
        const float shift = wheel.deltaY * 4.5f;
        viewMinMidi = std::clamp(viewMinMidi + shift, kMinMidiLimit, kMaxMidiLimit - vSpan);
        viewMaxMidi = viewMinMidi + vSpan;
    }
    updateScrollBars();
    repaint();
}

bool ToneBlobAudioProcessorEditor::keyPressed(const juce::KeyPress& key) {
    if (draftCurveNoteIndex >= 0) {
        if (key == juce::KeyPress::returnKey) { commitDraftCurve(); return true; }
        if (key == juce::KeyPress::escapeKey) { cancelDraftCurve(); return true; }
        if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) {
            if (auto* src = getPrimaryARASource()) {
                if (static_cast<size_t>(draftCurveNoteIndex) < src->detectedNotes.size()) {
                    pushUndo();
                    src->detectedNotes[static_cast<size_t>(draftCurveNoteIndex)].customCurve.clear();
                    syncNotesToAudio();
                }
            }
            draftCurveNoteIndex = -1;
            draftCurveNodes.clear();
            draftCurveBackup.clear();
            dragCurveNodeIndex = -1;
            hoveredCurveNodeIndex = -1;
            hoveredCurveInsertNote = -1;
            repaint();
            return true;
        }
    }
    if (shortcutsPanelOpen && capturingToolIdx >= 0) {
        if (key == juce::KeyPress::escapeKey) {
            capturingToolIdx = -1;
            repaint();
            return true;
        }
        const char ch = static_cast<char>(juce::CharacterFunctions::toLowerCase(key.getTextCharacter()));
        if ((ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9')) {
            const char oldKey = toolKeys[capturingToolIdx];
            for (int i = 0; i < 14; ++i) {
                if (i != capturingToolIdx && toolKeys[i] == ch) {
                    toolKeys[i] = oldKey; // Auto-swap duplicate shortcut!
                }
            }
            toolKeys[capturingToolIdx] = ch;
            capturingToolIdx = -1;
            saveShortcuts();
            repaint();
            return true;
        }
        return true;
    }
    if ((vibPanelOpen || pitchPanelOpen || levelPanelOpen || shortcutsPanelOpen || appearancePanelOpen) && key == juce::KeyPress::escapeKey) {
        closeAllFloatingPanels();
        repaint();
        return true;
    }
    // Smart Vovious-style Space transport:
    // - If internal preview is playing, Space stops preview without jump-starting Cubase.
    // - If Cubase is playing, pass Space through so Cubase stops cleanly.
    // - If Solo (S) is ON, Space solos vocal inside VST3 without starting Cubase music.
    // - If Solo (S) is OFF (default), pass Space through so Cubase plays vocal + music together.
    if (key == juce::KeyPress::spaceKey || key.getKeyCode() == 32 || key.getTextCharacter() == ' ') {
        if (editorIsPlaying) {
            stopEditorPlayback();
            return true;
        }
        auto* src = getPrimaryARASource();
        if (src != nullptr && src->lastHostPlaying.load(std::memory_order_relaxed)) {
            return false;
        }
        if (soloMode) {
            startEditorPlaybackFrom(editorPlayheadSample);
            return true;
        }
        return false;
    }
    if (key.getModifiers().isCommandDown() || key.getModifiers().isCtrlDown()) {
        if (key.getKeyCode() == 'Z' || key.getKeyCode() == 'z') {
            if (key.getModifiers().isShiftDown()) redo(); else undo();
            return true;
        }
        if (key.getKeyCode() == 'Y' || key.getKeyCode() == 'y') { redo(); return true; }
        if (key.getKeyCode() == 'A' || key.getKeyCode() == 'a') {
            if (auto* src = getPrimaryARASource()) {
                selectedNoteIndices.clear();
                for (int i = 0; i < static_cast<int>(src->detectedNotes.size()); ++i) selectedNoteIndices.insert(i);
                primarySelectedIndex = src->detectedNotes.empty() ? -1 : 0;
                repaint();
            }
            return true;
        }
    }
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey) {
        if (auto* src = getPrimaryARASource()) {
            if (!selectedNoteIndices.empty()) {
                pushUndo();
                for (int idx : selectedNoteIndices) {
                    if (idx >= 0 && static_cast<size_t>(idx) < src->detectedNotes.size()) {
                        src->detectedNotes[static_cast<size_t>(idx)].customCurve.clear();
                    }
                }
                syncNotesToAudio();
                repaint();
                return true;
            }
        }
    }
    const char c = static_cast<char>(juce::CharacterFunctions::toLowerCase(key.getTextCharacter()));
    int matchedIdx = -1;
    for (int i = 0; i < 14; ++i) {
        if (toolKeys[i] == c) { matchedIdx = i; break; }
    }
    if (matchedIdx < 0) return false;
    activeTool = kAllTools[matchedIdx];
    if (activeTool != ToolMode::Main) {
        voviousNoteIndex = -1;
        hoveredVoviousHandle = VoviousHandle::None;
    }
    if (activeTool != ToolMode::Draw && draftCurveNoteIndex >= 0) commitDraftCurve();
    setMouseCursor(getActiveToolCursor());
    repaint();
    return true;
}
