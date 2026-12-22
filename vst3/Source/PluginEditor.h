#pragma once
#include <JuceHeader.h>
#include <set>
#include <vector>
#include "PluginProcessor.h"

class MelodyneLookAndFeel : public juce::LookAndFeel_V4 {
public:
    bool darkMode = false;

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override;

    void drawButtonText(juce::Graphics& g, juce::TextButton& button,
                        bool shouldDrawButtonAsHighlighted,
                        bool shouldDrawButtonAsDown) override;

    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override;

    juce::Font getComboBoxFont(juce::ComboBox&) override {
        return juce::Font(11.5f, juce::Font::plain);
    }

    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override;

    void drawPopupMenuBackground(juce::Graphics& g, int width, int height) override;
    void drawPopupMenuItem(juce::Graphics& g, const juce::Rectangle<int>& area,
                           bool isSeparator, bool isActive, bool isHighlighted,
                           bool isTicked, bool hasSubMenu,
                           const juce::String& text, const juce::String& shortcutKeyText,
                           const juce::Drawable* icon, const juce::Colour* textColour) override;

    void drawScrollbar(juce::Graphics& g, juce::ScrollBar& scrollbar,
                       int x, int y, int width, int height,
                       bool isScrollbarVertical, int thumbStartPosition, int thumbSize,
                       bool isMouseOver, bool isMouseDown) override;
};

class ToneBlobAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     public juce::AudioProcessorEditorARAExtension,
                                     private juce::Timer,
                                     private juce::ScrollBar::Listener {
public:
    enum class ToolMode : int {
        Main = 0,
        Pitch,
        Formant,
        Amplitude,
        Timing,
        Split,
        Draw,
        Modulation,
        Drift,
        Sibilant,
        Attack,
        Fade,
        Pan,
        Zoom
    };

    explicit ToneBlobAudioProcessorEditor(ToneBlobAudioProcessor&);
    ~ToneBlobAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;
    void visibilityChanged() override;

private:
    enum class VoviousHandle : int {
        None = 0,
        DriftTopL,
        GainTopC,
        FormantTopR,
        TrimL,
        TrimR,
        SmoothBotL,
        ModBotC,
        FadeBotR,
        BtnAudition,
        BtnReset
    };

    void timerCallback() override;
    void scrollBarMoved(juce::ScrollBar*, double newRangeStart) override;
    void applyTheme();
    void rebuildToolCursors();
    juce::MouseCursor getActiveToolCursor() const;
    void updateScrollBars() noexcept;
    void fitViewToClip() noexcept;
    void pushUndo();
    void undo();
    void redo();
    void syncNotesToAudio();
    void openMenuPopup(int menuIndex);
    void openPitchMacroPopup();
    void openTimeMacroPopup();
    void openLevelMacroPopup();
    void openVibratoPopup();
    void openShortcutsPanel();
    void loadShortcuts();
    void saveShortcuts() const;
    void resetShortcuts();
    void loadSettings();
    void saveSettings() const;
    void autoDetectKeyAndScale();
    int findAdjacentSeamAt(juce::Point<float> pt, const std::vector<toneblob::NoteBlob>& notes,
                           const juce::Rectangle<float>& plot, double sr,
                           float& outSeamX, float& outSeamYMid) const noexcept;
    void mergeAdjacentNotes(int leftIdx);
    juce::Rectangle<float> getRailAutoKeyRect() const noexcept;
    juce::Rectangle<float> getRailAuditionRect() const noexcept;
    juce::Rectangle<float> getRailOriginalNotesRect() const noexcept;
    void closeAllFloatingPanels() noexcept;
    juce::Rectangle<float> getShortcutsToggleRect() const noexcept;
    juce::Rectangle<float> getPitchPanelBounds() const noexcept;
    juce::Rectangle<float> getPitchSliderRect(int index) const noexcept;
    juce::Rectangle<float> getPitchFooterBtnRect(int index) const noexcept;
    void paintPitchMacroPanel(juce::Graphics& g, int selectedCount) const;
    void applyPitchMacro();
    juce::Rectangle<float> getLevelPanelBounds() const noexcept;
    juce::Rectangle<float> getLevelSliderRect(int index) const noexcept;
    juce::Rectangle<float> getLevelFooterBtnRect(int index) const noexcept;
    void paintLevelMacroPanel(juce::Graphics& g, int selectedCount) const;
    void applyLevelMacro();
    juce::Rectangle<float> getShortcutsPanelBounds() const noexcept;
    juce::Rectangle<float> getShortcutRowRect(int index) const noexcept;
    juce::Rectangle<float> getShortcutFooterBtnRect(int index) const noexcept;
    void paintShortcutsPanel(juce::Graphics& g) const;
    void openAppearancePanel();
    void applyAppearancePreset(int presetIdx);
    void resetAppearanceSettings();
    juce::Colour adjustBgColour(juce::Colour c, bool isClassic) const noexcept;
    juce::Colour adjustNoteColour(juce::Colour c) const noexcept;
    float adjustGridAlpha(float baseAlpha) const noexcept;
    juce::Rectangle<float> getAppearancePanelBounds() const noexcept;
    juce::Rectangle<float> getAppearancePresetRect(int index) const noexcept;
    juce::Rectangle<float> getAppearanceSwatchRect(int index) const noexcept;
    juce::Rectangle<float> getAppearanceSliderRect(int index) const noexcept;
    juce::Rectangle<float> getAppearanceFooterBtnRect(int index) const noexcept;
    juce::Rectangle<float> getAppearanceLangBtnRect() const noexcept;
    void paintAppearancePanel(juce::Graphics& g) const;
    void drawToolIcon(juce::Graphics& g, ToolMode t, juce::Rectangle<float> r, juce::Colour col,
                      float strokeBoost = 0.0f) const;
    void drawOrganicBlobPath(juce::Path& path, float x, float width, float cy, float maxHalfH,
                             const std::vector<float>& peaks, float gainScale,
                             bool flatLeft, bool flatRight) const;
    void getTransitionArcGeometry(const toneblob::NoteBlob& a, const toneblob::NoteBlob& b,
                                  double sr, const juce::Rectangle<float>& plot,
                                  float& ax, float& ay, float& bx, float& by,
                                  float& c1x, float& c2x) const noexcept;
    juce::Rectangle<float> getVoviousOverlayRect(const toneblob::NoteBlob& b, double sr,
                                                 const juce::Rectangle<float>& plot) const noexcept;
    VoviousHandle hitTestVoviousHandle(juce::Point<float> pt, const toneblob::NoteBlob& b, double sr,
                                       const juce::Rectangle<float>& plot, bool& outInsideZone) const noexcept;
    void paintVoviousOverlay(juce::Graphics& g, const toneblob::NoteBlob& b, double sr,
                             const juce::Rectangle<float>& plot) const;
    static std::vector<toneblob::CurveNode> simplifyCurveToVoviousNodes(const std::vector<toneblob::CurveNode>& raw);
    static std::vector<toneblob::CurveNode> bakeVibratoNodes(const toneblob::NoteBlob& b, double sr,
                                                             float depthCents, float onsetPct, float rateHz,
                                                             float naturalPct, float fadeInPct, float tailDropCents);
    juce::Rectangle<float> getDraftBarBounds(const toneblob::NoteBlob& b, double sr,
                                             const juce::Rectangle<float>& plot) const noexcept;
    void commitDraftCurve();
    void cancelDraftCurve();
    juce::Rectangle<float> getVibPanelBounds() const noexcept;
    juce::Rectangle<float> getVibSliderRect(int index) const noexcept;
    juce::Rectangle<float> getVibPresetRect(int index) const noexcept;
    juce::Rectangle<float> getVibFooterBtnRect(int index) const noexcept;
    void paintVibratoPanel(juce::Graphics& g, int selectedCount) const;
    void applyVibratoParamsToSelected(bool enabled);
    void bakeVibratoToVoviousDraw();
    void paintFloatingPalette(juce::Graphics& g) const;
    ToolMode hitTestPalette(juce::Point<float> pt) const noexcept;
    int hitTestPaletteIndex(juce::Point<float> pt) const noexcept;
    juce::Rectangle<float> getPaletteBounds() const noexcept;
    juce::Rectangle<float> getToolButtonRect(int index) const noexcept;
    juce::Rectangle<float> getModeToggleRect(int index) const noexcept;
    juce::Rectangle<float> getTrackToggleRect() const noexcept;
    juce::Rectangle<float> getPlayToggleRect() const noexcept;
    juce::Rectangle<float> getAuditionToggleRect() const noexcept;
    juce::Rectangle<float> getSoloToggleRect() const noexcept;
    juce::Rectangle<float> getMacroBtnRect(int index) const noexcept;
    void auditionNoteAt(int index, bool force = false) const noexcept;
    void toggleEditorPlayback();
    void startEditorPlaybackFrom(int64_t sample);
    void stopEditorPlayback();
    int hitTestToolStrip(juce::Point<float> pt) const noexcept;
    int hitTestTransitionArc(juce::Point<float> pt, const std::vector<toneblob::NoteBlob>& notes,
                             const juce::Rectangle<float>& plot, double sr) const noexcept;
    int hitTestNoteAt(juce::Point<float> pt, const std::vector<toneblob::NoteBlob>& notes,
                      const juce::Rectangle<float>& plot, double sr, int& outEdge) const noexcept;
    juce::String formatMidiLabel(float midi) const;

    ToneBlobARAAudioSource* getPrimaryARASource() const noexcept;
    juce::Rectangle<float> getEditorPlotBounds() const noexcept;
    juce::Rectangle<float> getBlobSliderRect() const noexcept;
    juce::Rectangle<float> getCornerZoomRect() const noexcept;
    float timeToScreenX(double sec, const juce::Rectangle<float>& plot) const noexcept;
    double screenXToTime(float x, const juce::Rectangle<float>& plot) const noexcept;
    float midiToScreenY(float midi, const juce::Rectangle<float>& plot) const noexcept;
    float screenYToMidi(float y, const juce::Rectangle<float>& plot) const noexcept;

    ToneBlobAudioProcessor& audioProcessor;
    MelodyneLookAndFeel lnf;

    juce::ComboBox keyBox, scaleBox;
    juce::TextButton undoBtn { "<" }, redoBtn { ">" }, zoomOutBtn { "-" }, zoomInBtn { "+" }, fitBtn { "Fit" };
    juce::TextButton menuBtns[5];
    juce::ScrollBar hScrollBar { false };
    juce::ScrollBar vScrollBar { true };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAtt, scaleAtt;

    ToolMode activeTool = ToolMode::Pitch;
    juce::MouseCursor toolCursors[14];
    juce::MouseCursor grabbingHandCursor;
    bool toolCursorsReady = false;
    bool showTrackRail = true;
    bool darkMode = false;
    bool isBypassed = false;
    bool snapToScale = true;
    bool noteAuditionEnabled = true;
    bool soloMode = false;
    bool showOriginalNotes = true;
    bool isCompactWidth = false;

    // Hold-to-audition state (~125ms press delay, stops immediately on release)
    bool holdAuditionPending = false;
    bool holdAuditionPlaying = false;
    int holdAuditionNoteIdx = -1;
    int holdAuditionTicks = 0;

    std::set<int> selectedNoteIndices;
    int primarySelectedIndex = -1;
    int hoveredNoteIndex = -1;
    int voviousNoteIndex = -1;
    VoviousHandle hoveredVoviousHandle = VoviousHandle::None;
    VoviousHandle activeVoviousHandle = VoviousHandle::None;
    int hoveredTransitionIndex = -1;
    int hoveredPaletteIndex = -1;
    float hoverSplitX = -1.0f;
    int hoverSplitNote = -1;
    int hoverMergeLeftIdx = -1;
    float hoverMergeX = -1.0f;
    float hoverMergeYMid = 0.0f;

    // Vovious-style Draw tool draft editing (hollow circle nodes + floating [✕ | ✓] bar)
    int draftCurveNoteIndex = -1;
    std::vector<toneblob::CurveNode> draftCurveNodes;
    std::vector<toneblob::CurveNode> draftCurveBackup;
    int dragCurveNodeIndex = -1;
    float dragCurveNodeStartOffset = 0.0f;
    bool drawPendingAnchor = false;
    int hoveredCurveNodeIndex = -1;
    int hoveredCurveInsertNote = -1;
    float hoveredCurveInsertT = 0.0f;
    float hoveredCurveInsertOff = 0.0f;
    int hoveredDraftBtn = 0; // 0=none, 1=cancel, 2=apply

    // Interactive Vibrato editor panel (matching web UI)
    bool vibPanelOpen = false;
    float vibDepthCents = 42.0f;
    float vibOnsetPct = 38.0f;
    float vibRateHz = 5.5f;
    float vibNaturalPct = 72.0f;
    float vibFadeInPct = 45.0f;
    float vibTailDropCents = -8.0f;
    int activeVibSlider = -1;
    int hoveredVibBtn = -1; // 0..4 presets, 10=bake, 11=close, 12=apply

    // Interactive Correct Pitch Macro panel (matching screenshot)
    bool pitchPanelOpen = false;
    float pitchMacroCenter = 85.0f;
    float pitchMacroDrift = 65.0f;
    int activePitchSlider = -1;
    int hoveredPitchBtn = -1; // 0=close, 1=apply

    // Interactive Leveling Macro panel (matching screenshot)
    bool levelPanelOpen = false;
    float lvlSoftBoostPct = 50.0f;
    float lvlLoudCutPct = 50.0f;
    float lvlSibilantDb = 0.0f;
    int activeLevelSlider = -1;
    int hoveredLevelBtn = -1; // 0=close, 1=apply

    // Configurable Keyboard Shortcuts panel (persisted via juce::PropertiesFile)
    bool shortcutsPanelOpen = false;
    char toolKeys[14] = { '1', '2', '3', '4', '5', '6', 'h', 'm', '7', 'f', 'a', 'z', 'd', 's' };
    int capturingToolIdx = -1;
    int hoveredShortcutIdx = -1;
    int hoveredShortcutBtn = -1; // 0=reset, 1=close

    // Appearance & Colors panel (persisted via juce::PropertiesFile)
    bool appearancePanelOpen = false;
    bool appearanceLangVi = true;   // true = Tiếng Việt (mặc định), false = English
    int appearancePresetIdx = 0; // 0..5, -1 = custom
    float bgBrightness = 0.0f;      // -40 .. +40 (%)
    float bgContrast = 100.0f;      //  50 .. 160 (%)
    float bgHue = 220.0f;           //   0 .. 360 (deg)
    float bgTint = 0.0f;            //   0 .. 100 (%)
    float noteHue = 0.0f;           // -180 .. +180 (deg)
    float noteBrightness = 100.0f;  //  60 .. 140 (%)
    float noteContrast = 100.0f;    //  60 .. 160 (%)
    float noteSaturation = 100.0f;  //  30 .. 160 (%)
    int activeAppearanceSlider = -1;
    int hoveredAppearanceBtn = -1;  // 0..5 presets, 10..15 swatches, 20=reset, 21=close, 22=lang

    // Right-click hold-drag-release palette
    bool paletteOpen = false;
    bool paletteDragged = false;
    juce::Point<float> paletteOrigin;
    juce::Point<float> paletteDownPos;

    // Cached toolbar geometry computed in resized()
    float modeStripX = 0.0f;
    float toolStripX = 0.0f;
    float readoutX = 0.0f;
    float macroStripX = 0.0f;
    bool showModeStrip = true;
    bool showReadouts = true;

    // Active drag operation
    enum class DragKind {
        None,
        NotePitch,
        NoteMod,
        NoteDrift,
        NoteFormant,
        NoteAmp,
        NoteAttack,
        NoteFade,
        NoteTiming,
        NoteResizeLeft,
        NoteResizeRight,
        Transition,
        DrawCurve,
        DragCurveNode,
        VibSlider,
        PitchSlider,
        LevelSlider,
        AppearanceSlider,
        Pan,
        ZoomDrag,
        CornerZoom,
        BlobScaleDrag,
        Marquee
    };
    DragKind dragKind = DragKind::None;
    int dragNoteIndex = -1;
    float dragStartX = 0.0f;
    float dragStartY = 0.0f;
    float dragCurrX = 0.0f;
    float dragCurrY = 0.0f;
    float dragInitVal = 0.0f;
    int64_t dragInitStartSample = 0;
    int64_t dragInitEndSample = 0;
    double dragInitViewStart = 0.0;
    double dragInitViewSpan = 6.5;
    float dragInitViewMinMidi = 46.0f;
    float dragInitViewMaxMidi = 72.0f;
    float dragInitBlobScale = 1.0f;
    double zoomAnchorTime = 0.0;
    float zoomAnchorMidi = 60.0f;
    bool zoomDidDrag = false;
    bool zoomAltDown = false;
    std::vector<toneblob::NoteBlob> dragInitNotes;
    struct WorldDrawPt {
        double timeSec = 0.0;
        float midi = 60.0f;
    };
    std::vector<WorldDrawPt> drawStrokeWorld;
    std::vector<toneblob::CurveNode> drawStroke;
    juce::String dragTooltipText;
    bool showDragTooltip = false;

    // Viewport state
    double viewStartSec = 0.0;
    double viewSpanSec = 6.5;
    float viewMinMidi = 46.0f;
    float viewMaxMidi = 72.0f;
    float blobScale = 1.0f;
    bool autoFitted = false;
    bool pendingAnalyze = true;
    int analyzeRetryCountdown = 0;
    ToneBlobARAAudioSource* lastPrimarySource = nullptr;

    // Undo / Redo snapshots
    std::vector<std::vector<toneblob::NoteBlob>> undoStack;
    std::vector<std::vector<toneblob::NoteBlob>> redoStack;

    // Independent Melodyne-style editor playbar (never hijacked by Cubase host transport)
    int64_t editorPlayheadSample = 0;
    bool editorIsPlaying = false;

    // Remembered host BPM, audition dedupe & idle repaint guard
    double hostBpm = 120.0;
    float lastAuditionMidi = -999.0f;
    int64_t lastTimerPh = -2;
    int64_t lastTimerPrevPh = -2;
    int lastTimerBpm = -1;
    size_t lastTimerNoteCount = 0;
    bool lastTimerAudition = false;
    bool lastTimerHostPlaying = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ToneBlobAudioProcessorEditor)
};
