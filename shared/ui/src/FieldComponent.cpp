// SPDX-FileCopyrightText: 2026 Trond Lossius
// SPDX-License-Identifier: AGPL-3.0-or-later

/** @file FieldComponent.cpp
    @brief Drawing, hit-testing, dragging, spread editing, virtual speaker editing and zoom of the XY pad. */

#include "tlos/FieldComponent.h"
#include "tlos/LookAndFeel.h"
#include "tlos/Parameters.h"

#include "tlos/Groups.h"
#include "tlos/Polar.h"

#include <algorithm>
#include <cmath>
#include <functional>

namespace tlos
{

namespace
{
/** The largest 1, 2 or 5 times a power of ten that is not more than `x` (x must be positive). */
double niceStepBelow (double x)
{
    const double base = std::pow (10.0, std::floor (std::log10 (x)));
    const double m = x / base;
    return (m >= 5.0 ? 5.0 : m >= 2.0 ? 2.0 : 1.0) * base;
}

/// View size ratio between two zoom levels.
constexpr double kZoomStep = 1.5;
/// Never zoom in closer than +-2 m (or the whole room, if that is smaller).
constexpr double kMinHalf = 2.0;
/// Mouse grab distance in pixels for speakers and virtual speakers (sources use FieldComponent::kSourceRadius).
constexpr float kGrabRadius = 14.0f;
/// Space in pixels around the plane (the labels are drawn inside it).
constexpr float kMargin = 0.0f;

/** Own colour of source `index`: hues spaced by the golden ratio, so neighbours are easy to tell apart. */
juce::Colour individualColour (int index)
{
    const float hue = std::fmod ((float) index * 0.61803398875f, 1.0f);
    return juce::Colour::fromHSV (hue, 0.55f, 0.98f, 1.0f);
}

}

FieldComponent::FieldComponent (SpatialProcessor& p)
    : processor (p)
{
    auto& apvts = processor.getValueTreeState();
    for (int i = 0; i < tlos::kMaxChannels; ++i)
    {
        srcXp[(size_t) i] = apvts.getParameter (params::sourceId (i, 'x'));
        srcYp[(size_t) i] = apvts.getParameter (params::sourceId (i, 'y'));
        srcSpreadP[(size_t) i] = apvts.getParameter (params::spreadId (i));
        spkXp[(size_t) i] = apvts.getParameter (params::speakerId (i, 'x'));
        spkYp[(size_t) i] = apvts.getParameter (params::speakerId (i, 'y'));
        if (processor.usesHeight())
        {
            srcZp[(size_t) i] = apvts.getParameter (params::sourceId (i, 'z'));
            spkZp[(size_t) i] = apvts.getParameter (params::speakerId (i, 'z'));
        }
        srcMuteRaw[(size_t) i] = apvts.getRawParameterValue (params::sourceMuteId (i));
        srcSoloRaw[(size_t) i] = apvts.getRawParameterValue (params::sourceSoloId (i));
        spkMuteRaw[(size_t) i] = apvts.getRawParameterValue (params::speakerMuteId (i));
        spkSoloRaw[(size_t) i] = apvts.getRawParameterValue (params::speakerSoloId (i));
    }

    setWantsKeyboardFocus (true);

    viewHalf = lastRoomHalf = roomHalf();
    timerCallback();
    startTimerHz (30);
}

FieldComponent::~FieldComponent()
{
    stopTimer();
}

void FieldComponent::setShowOverlay (bool shouldShow)
{
    showOverlay = shouldShow;
    repaint();
}

void FieldComponent::updateOverlay (const IncludedSpeakers&, const std::vector<VirtualSpeaker>&) {}

void FieldComponent::paintOverlay (juce::Graphics&) {}
void FieldComponent::paintSourceFocus (juce::Graphics&, Vec2, double, juce::Colour) const {}

void FieldComponent::paintBackdrop (juce::Graphics&) {}

namespace
{
/** Tints a region faintly and draws its outline dashed, in a neutral grey. */
void paintRegion (juce::Graphics& g, const juce::Path& region)
{
    g.setColour (colours::muted.withAlpha (0.04f));
    g.fillPath (region);

    juce::Path dashed;
    const float dashes[] { 5.0f, 4.0f };
    juce::PathStrokeType (1.2f).createDashedStroke (dashed, region, dashes, 2);
    g.setColour (colours::muted.withAlpha (0.25f));
    g.fillPath (dashed);
}
}

void FieldComponent::paintFalloffRegion (juce::Graphics& g, const Hull& hull) const
{
    if (! hull.hasArea())
        return;

    juce::Path region;
    bool first = true;
    for (const auto& corner : hull.getCorners())
    {
        const auto p = toView (corner.x, corner.y);
        if (first)
            region.startNewSubPath (p);
        else
            region.lineTo (p);
        first = false;
    }
    region.closeSubPath();
    paintRegion (g, region);
}

void FieldComponent::paintFalloffCircle (juce::Graphics& g, double radius) const
{
    if (! (radius > 0.0))
        return;

    const auto centre = toView (0.0, 0.0);
    const float r = std::abs (toView (radius, 0.0).x - centre.x);
    juce::Path region;
    region.addEllipse (centre.x - r, centre.y - r, 2.0f * r, 2.0f * r);
    paintRegion (g, region);
}

SourceGains FieldComponent::getLinkGains (int, Vec2, double) const { return {}; }

void FieldComponent::setShowSpeakerLevels (bool shouldShow)
{
    showSpeakerLevels = shouldShow;
    speakerLevels.fill (0.0f);
    speakerHold.fill (0.0f);
    repaint();
}

void FieldComponent::setShowSourceLevels (bool shouldShow)
{
    showSourceLevels = shouldShow;
    sourceLevels.fill (0.0f);
    repaint();
}

void FieldComponent::setShowLinks (bool shouldShow)
{
    showLinks = shouldShow;
    repaint();
}

int FieldComponent::activeSources() const  { return processor.getActiveSources(); }
int FieldComponent::activeSpeakers() const { return processor.getActiveSpeakers(); }

juce::RangedAudioParameter* FieldComponent::parameter (const Handle& h, char axis) const
{
    const auto i = (size_t) h.index;
    const bool horizontal = axis == 'x';
    auto* x = h.isSource ? srcXp[i] : spkXp[i];
    auto* y = h.isSource ? srcYp[i] : spkYp[i];
    auto* z = h.isSource ? srcZp[i] : spkZp[i];

    switch (viewPlane)
    {
        case Plane::Side: return horizontal ? y : z;
        case Plane::Back: return horizontal ? x : z;
        case Plane::Top:  break;
    }
    return horizontal ? x : y;
}

void FieldComponent::setPlane (Plane newPlane)
{
    if (newPlane != Plane::Top && ! processor.usesHeight())
        return;
    if (newPlane == viewPlane)
        return;

    release();
    viewPlane = newPlane;
    hovered.reset();
    viewHalf = roomHalf();
    viewCentre = {};
    repaint();
    if (onHintChanged)
        onHintChanged();
}

Point3 FieldComponent::position3 (const Handle& h) const
{
    if (h.isVirtual)
    {
        const auto i = (size_t) h.index;
        return i < virtualSpeakers.size() ? Point3 { virtualSpeakers[i].position.x, virtualSpeakers[i].position.y, 0.0 } : Point3 {};
    }

    const auto read = [] (juce::RangedAudioParameter* prm) { return prm != nullptr ? (double) prm->convertFrom0to1 (prm->getValue()) : 0.0; };
    const auto i = (size_t) h.index;
    return { read (h.isSource ? srcXp[i] : spkXp[i]), read (h.isSource ? srcYp[i] : spkYp[i]), read (h.isSource ? srcZp[i] : spkZp[i]) };
}

double FieldComponent::depthOf (const Handle& h) const
{
    const auto p = position3 (h);
    return viewPlane == Plane::Top ? p.z : viewPlane == Plane::Side ? p.x : -p.y;
}

juce::Point<double> FieldComponent::position (const Handle& h) const
{
    if (h.isVirtual)
    {
        const auto i = (size_t) h.index;
        return i < virtualSpeakers.size() ? juce::Point<double> (virtualSpeakers[i].position.x, virtualSpeakers[i].position.y) : juce::Point<double>();
    }

    const auto read = [] (juce::RangedAudioParameter* prm) { return (double) prm->convertFrom0to1 (prm->getValue()); };
    return { read (parameter (h, 'x')), read (parameter (h, 'y')) };
}

juce::Rectangle<float> FieldComponent::planeBounds() const
{
    const auto area = getLocalBounds().toFloat().reduced (kMargin);
    const float side = std::min (area.getWidth(), area.getHeight());
    return juce::Rectangle<float> (side, side).withCentre (getLocalBounds().toFloat().getCentre());
}

juce::Point<float> FieldComponent::toView (double x, double y) const
{
    const auto r = planeBounds();
    return { r.getX() + r.getWidth() * (float) ((x - viewCentre.x) / (2.0 * viewHalf) + 0.5),
             r.getBottom() - r.getHeight() * (float) ((y - viewCentre.y) / (2.0 * viewHalf) + 0.5) };
}

juce::Point<double> FieldComponent::fromView (juce::Point<float> p) const
{
    const auto r = planeBounds();
    return { viewCentre.x + (((double) (p.x - r.getX()) / r.getWidth()) - 0.5) * 2.0 * viewHalf,
             viewCentre.y + (((double) (r.getBottom() - p.y) / r.getHeight()) - 0.5) * 2.0 * viewHalf };
}

std::vector<int> FieldComponent::drawingOrder (bool isSource, int count, bool isVirtual) const
{
    std::vector<int> order ((size_t) std::max (count, 0));
    for (int i = 0; i < count; ++i)
        order[(size_t) i] = i;

    if (processor.usesHeight() && ! isVirtual)
        std::stable_sort (order.begin(), order.end(), [this, isSource] (int a, int b) { return depthOf ({ isSource, a }) < depthOf ({ isSource, b }) - 1e-3; });

    return order;
}

float FieldComponent::behind (const Handle& h) const
{
    return processor.usesHeight() && depthOf (h) < -0.05 ? kBehindAlpha : 1.0f;
}

std::optional<FieldComponent::Handle> FieldComponent::findHandleAt (juce::Point<float> p, bool ignoreEditModes) const
{
    std::optional<Handle> best;
    float bestDistance = 1e9f;

    // Sources are grabbed only inside their drawn (inner) circle, so that the large spread circle of one
    // source can never hide another source. Speakers have a slightly generous target.
    const auto consider = [&] (bool isSource, int count, bool isVirtual = false)
    {
        const float reach = isSource ? kSourceRadius : kGrabRadius;

        for (const int i : drawingOrder (isSource, count, isVirtual)) // what is drawn on top wins ties
        {
            const Handle h { isSource, i, isVirtual };
            const auto pos = position (h);
            const float d = toView (pos.x, pos.y).getDistanceFrom (p);
            if (d <= reach && d <= bestDistance)
            {
                bestDistance = d;
                best = h;
            }
        }
    };

    // Speakers first, then sources with <=, so that on a tie the source (drawn on top) wins.
    // Handles that the current edit mode locks are not grabbable.
    if (ignoreEditModes || processor.canEditSpeakers()) consider (false, activeSpeakers());
    if (! ignoreEditModes && canEditVirtualSpeakers())  consider (false, (int) virtualSpeakers.size(), true);
    if (ignoreEditModes || processor.canEditSources())  consider (true, activeSources());
    return best;
}

FieldComponent::DragMode FieldComponent::dragModeFor (const juce::ModifierKeys& mods) noexcept
{
    const bool alt = mods.isAltDown(), cmd = mods.isCommandDown(), shift = mods.isShiftDown();

    if (alt && cmd)   return DragMode::SpreadOne;
    if (alt && shift) return DragMode::Scale;
    if (cmd && shift) return DragMode::Rotate;
    if (alt)          return DragMode::SpreadGroup;
    if (cmd)          return DragMode::MoveOne;
    return DragMode::Move;
}

bool FieldComponent::isSpreadModifier (const juce::ModifierKeys& mods) noexcept
{
    const auto mode = dragModeFor (mods);
    return mode == DragMode::SpreadGroup || mode == DragMode::SpreadOne;
}

double FieldComponent::getSpread (int source) const
{
    if (source < 0 || source >= tlos::kMaxChannels || ! processor.usesSpread())
        return 0.0;

    auto* prm = srcSpreadP[(size_t) source];
    return (double) prm->convertFrom0to1 (prm->getValue());
}

void FieldComponent::setSpread (int source, double metres)
{
    if (source < 0 || source >= tlos::kMaxChannels || ! processor.canEditSources())
        return;

    auto* prm = srcSpreadP[(size_t) source];
    prm->setValueNotifyingHost (prm->convertTo0to1 (juce::jlimit (0.0f, params::kMaxSpread, (float) metres)));
}

juce::Colour FieldComponent::sourceColour (int source, const tlos::SourceGroups& groups)
{
    const int id = groups.groupOf (source);
    if (id > 0)
        for (int i = 0; i < tlos::kMaxChannels; ++i)
            if (groups.groupOf (i) == id)
                return individualColour (i); // the lowest member

    return individualColour (source);
}

bool FieldComponent::isSingleSourceModifier (const juce::ModifierKeys& mods) noexcept
{
    return dragModeFor (mods) == DragMode::MoveOne;
}

void FieldComponent::notifySelectionChanged()
{
    if (onSelectionChanged)
        onSelectionChanged();
}

bool FieldComponent::canEdit (bool ofSources) const
{
    return ofSources ? processor.canEditSources() : processor.canEditSpeakers();
}

int FieldComponent::activeCount (bool ofSources) const
{
    return ofSources ? activeSources() : activeSpeakers();
}

bool FieldComponent::isSelected (bool ofSources, int index) const
{
    return selectionIsSpeakers == ! ofSources && std::binary_search (selection.begin(), selection.end(), index);
}

void FieldComponent::setSelectionOf (bool ofSources, std::vector<int> indices)
{
    const int n = activeCount (ofSources);
    indices.erase (std::remove_if (indices.begin(), indices.end(), [n] (int s) { return s < 0 || s >= n; }), indices.end());
    std::sort (indices.begin(), indices.end());
    indices.erase (std::unique (indices.begin(), indices.end()), indices.end());

    const bool speakers = ! ofSources && ! indices.empty();   // an empty selection holds sources
    if (indices == selection && speakers == selectionIsSpeakers)
        return;

    selection = std::move (indices);
    selectionIsSpeakers = speakers;
    repaint();
    notifySelectionChanged();
}

void FieldComponent::setSelection (std::vector<int> sources)
{
    setSelectionOf (true, std::move (sources));
}

void FieldComponent::setSpeakerSelection (std::vector<int> speakers)
{
    setSelectionOf (false, std::move (speakers));
}

std::vector<int> FieldComponent::movingSetFor (bool ofSources, int index) const
{
    if (isSelected (ofSources, index))
        return selection;

    return (ofSources ? processor.getSourceGroups() : processor.getSpeakerGroups()).membersOf (index, activeCount (ofSources));
}

std::vector<int> FieldComponent::movingSet (int source) const
{
    return movingSetFor (true, source);
}

std::vector<int> FieldComponent::movingSpeakerSet (int speaker) const
{
    return movingSetFor (false, speaker);
}

bool FieldComponent::canGroupSelection() const
{
    const bool ofSources = ! selectionIsSpeakers;
    if (! canEdit (ofSources) || selection.size() < 2)
        return false;

    auto g = ofSources ? processor.getSourceGroups() : processor.getSpeakerGroups();
    const auto before = g;
    g.group (selection);
    return ! (g == before);
}

bool FieldComponent::canUngroupSelection() const
{
    const bool ofSources = ! selectionIsSpeakers;
    if (! canEdit (ofSources))
        return false;

    const auto g = ofSources ? processor.getSourceGroups() : processor.getSpeakerGroups();
    return std::any_of (selection.begin(), selection.end(), [&] (int s) { return g.groupOf (s) > 0; });
}

bool FieldComponent::groupSelection()
{
    if (! canGroupSelection())
        return false;

    const bool ofSources = ! selectionIsSpeakers;
    auto g = ofSources ? processor.getSourceGroups() : processor.getSpeakerGroups();
    g.group (selection);
    if (ofSources) { processor.setSourceGroups (g); groups = g; }
    else           { processor.setSpeakerGroups (g); speakerGroups = g; }
    setSelectionOf (ofSources, g.membersOf (selection.front(), activeCount (ofSources))); // the selection grows to the merged group
    repaint();
    notifySelectionChanged();
    return true;
}

bool FieldComponent::ungroupSelection()
{
    if (! canUngroupSelection())
        return false;

    const bool ofSources = ! selectionIsSpeakers;
    auto g = ofSources ? processor.getSourceGroups() : processor.getSpeakerGroups();
    g.ungroup (selection);
    if (ofSources) { processor.setSourceGroups (g); groups = g; }
    else           { processor.setSpeakerGroups (g); speakerGroups = g; }
    repaint();
    notifySelectionChanged();
    return true;
}

bool FieldComponent::keyPressed (const juce::KeyPress& key)
{
    // G / Shift+G, and Cmd+G / Cmd+Shift+G. A host may keep the Cmd combinations for itself (Reaper does: Cmd+G is its own group command), so the
    // plain keys are the ones that always arrive; with Option or Ctrl (Windows: Ctrl is the Cmd key) held it is some other shortcut.
    const auto mods = key.getModifiers();
    if (juce::CharacterFunctions::toUpperCase ((juce::juce_wchar) key.getKeyCode()) == 'G' && ! mods.isAltDown() && (mods.isCommandDown() || ! mods.isCtrlDown()))
        return mods.isShiftDown() ? ungroupSelection() : groupSelection();

    if (key == juce::KeyPress::escapeKey && ! selection.empty())
    {
        clearSelection();
        return true;
    }

    return false;
}

juce::String FieldComponent::nameOf (const Handle& h) const
{
    return (h.isSource ? juce::String ("Source ") : h.isVirtual ? juce::String ("Virtual speaker ") : processor.getOutputNoun() + " ") + juce::String (h.index + 1);
}

juce::String FieldComponent::positionText (const Handle& h) const
{
    const auto p = position (h);

    if (processor.usesHeight() && ! h.isVirtual)
    {
        const auto space = position3 (h);
        const auto degree = juce::String (juce::CharPointer_UTF8 ("\xc2\xb0"));
        const auto clean3 = [] (double v) { return std::abs (v) < 0.005 ? 0.0 : v; };
        if (processor.getCoordinateMode() == SpatialProcessor::CoordinateMode::Polar)
        {
            const auto polar = toSpherical (space);
            return "azimuth " + juce::String (std::abs (polar.azimuthDegrees) < 0.05 ? 0.0 : polar.azimuthDegrees, 1) + degree
                 + ", elevation " + juce::String (std::abs (polar.elevationDegrees) < 0.05 ? 0.0 : polar.elevationDegrees, 1) + degree
                 + ", " + juce::String (polar.distance, 2) + " m";
        }
        return "x " + juce::String (clean3 (space.x), 2) + ", y " + juce::String (clean3 (space.y), 2) + ", z " + juce::String (clean3 (space.z), 2) + " m";
    }

    if (processor.getCoordinateMode() == SpatialProcessor::CoordinateMode::Polar)
    {
        const auto polar = toPolar ({ p.x, p.y });
        return "azimuth " + juce::String (std::abs (polar.azimuthDegrees) < 0.05 ? 0.0 : polar.azimuthDegrees, 1)
             + juce::String (juce::CharPointer_UTF8 ("\xc2\xb0")) + ", distance " + juce::String (polar.distance, 2) + " m";
    }

    const auto clean = [] (double v) { return std::abs (v) < 0.005 ? 0.0 : v; };
    return "x " + juce::String (clean (p.x), 2) + " m, y " + juce::String (clean (p.y), 2) + " m";
}

Hint FieldComponent::getHint() const
{
   #if JUCE_MAC
    const juce::String cmd ("Cmd"), option ("Option");
   #else
    const juce::String cmd ("Ctrl"), option ("Alt");
   #endif
    const juce::String shift ("Shift"), drag ("Drag"), click ("Click"), doubleClick ("Double-click"), rightClick ("Right-click");

    Hint hint;
    const auto subject = dragging ? dragging : hovered;
    const auto turnsAlone = [] (const auto& columns) { return std::any_of (columns.begin(), columns.end(), [] (const auto& c) { return c.isAngle; }); };
    const juce::String turnText = "Turn it (or rotate the group)";

    if (subject)
    {
        hint.heading = nameOf (*subject);
        hint.position = positionText (*subject);
    }

    if (subject && subject->isSource)
    {
        const auto current = processor.getSourceGroups();
        hint.colour = sourceColour (subject->index, current);
        if (const int id = current.groupOf (subject->index); id > 0)
            hint.group = "Group " + juce::String (id) + " (" + juce::String (current.sizeOf (id, activeSources())) + " sources)";

        if (! processor.canEditSources())
        {
            hint.groups = { { "Move", { { { drag }, "Set Sources to Edit first" } } },
                            { "More", { { { click }, "Show its values" }, { { rightClick }, "Mute, solo or test" } } } };
            return hint;
        }

        hint.groups.push_back ({ "Move", { { { drag }, "Move it (and its group)" },
                                           { { cmd, drag }, "Move this one only" } } });

        HintGroup shape { juce::String (juce::CharPointer_UTF8 ("Shape \xc2\xb7 drag up or down")), {} };
        HintGroup more { "More", {} };
        if (processor.usesSpread())
        {
            shape.rows.push_back ({ { option, drag }, "Spread wider / narrower" });
            more.rows.push_back ({ { option, doubleClick }, "Reset spread" });
        }
        shape.rows.push_back ({ { option, shift, drag }, "Group apart / together" });
        shape.rows.push_back ({ { cmd, shift, drag }, turnsAlone (processor.getSourceColumns()) ? turnText : juce::String ("Rotate the group") });
        more.rows.push_back ({ { rightClick }, "Mute, solo or test" });
        hint.groups.push_back (std::move (shape));
        hint.groups.push_back (std::move (more));
    }
    else if (subject && subject->isVirtual)
    {
        hint.groups = { { "Move", { { { drag }, "Move it" } } },
                        { "More", { { { doubleClick }, "Remove it" } } } };
    }
    else if (subject)
    {
        const auto noun = processor.getOutputNoun();
        const auto current = processor.getSpeakerGroups();
        if (const int id = current.groupOf (subject->index); id > 0)
            hint.group = "Group " + juce::String (id) + " (" + juce::String (current.sizeOf (id, activeSpeakers())) + " " + noun.toLowerCase() + "s)";

        if (! processor.canEditSpeakers())
        {
            hint.groups = { { "Move", { { { drag }, "Set " + noun + "s to Edit first" } } },
                            { "More", { { { click }, "Show its values" }, { { rightClick }, "Mute, solo, exclude or test" } } } };
            return hint;
        }

        hint.groups = { { "Move", { { { drag }, "Move it (and its group)" },
                                    { { cmd, drag }, "Move this one only" } } },
                        { juce::String (juce::CharPointer_UTF8 ("Shape \xc2\xb7 drag up or down")), { { { option, shift, drag }, "Group apart / together" },
                                                                                                       { { cmd, shift, drag }, turnsAlone (processor.getSpeakerColumns()) ? turnText : juce::String ("Rotate the group") } } },
                        { "More", { { { rightClick }, "Mute, solo, exclude or test" } } } };
    }
    else
    {
        hint.heading = "Pad";

        if (processor.canEditSources() || processor.canEditSpeakers())
            hint.groups = { { "Select", { { { drag }, "Draw a box around sources or " + processor.getOutputNoun().toLowerCase() + "s" },
                                          { { shift, click }, "Add or remove one" } } },
                            { "Group the selection", { { { "G" }, "Group (or Cmd G)" },
                                                       { { shift, "G" }, "Ungroup" } } } };
        else
            hint.groups = { { "Everything is locked", { { { click }, "Set Sources or " + processor.getOutputNoun() + "s to Edit to move them" } } } };

        if (canEditVirtualSpeakers())
            hint.groups.push_back ({ "Virtual speakers", { { { doubleClick }, "Add one here" } } });
    }

    return hint;
}

void FieldComponent::writeDragPositions (const std::vector<Vec2>& positions)
{
    const auto set = [this] (juce::RangedAudioParameter* prm, double v)
    {
        const float clamped = juce::jlimit (-(float) roomHalf(), (float) roomHalf(), (float) v);
        prm->setValueNotifyingHost (prm->convertTo0to1 (clamped));
    };

    const bool ofSources = ! dragging || dragging->isSource;
    for (size_t i = 0; i < dragSources.size() && i < positions.size(); ++i)
    {
        set (parameter ({ ofSources, dragSources[i] }, 'x'), positions[i].x);
        set (parameter ({ ofSources, dragSources[i] }, 'y'), positions[i].y);
    }
}

void FieldComponent::moveSelectionTo (juce::Point<float> p)
{
    if (dragSources.empty() || ! dragging || ! canEdit (dragging->isSource))
        return;

    // The grabbed handle goes to the pointer and the others keep their offsets to it; the movement is
    // limited as a whole, so that the shape never changes when a member would leave the pad.
    const auto pos = fromView (p);
    const auto delta = tlos::clampTranslation (dragStart, { pos.x - dragGrabStart.x, pos.y - dragGrabStart.y },
                                                 roomHalf());

    auto moved = dragStart;
    for (auto& q : moved)
    {
        q.x += delta.x;
        q.y += delta.y;
    }
    writeDragPositions (moved);
}

void FieldComponent::updateMarqueeSelection()
{
    if (! marquee)
        return;

    const auto inside = marquee->expanded (0.0f);
    const auto pick = [&] (bool ofSources)
    {
        std::vector<int> picked;
        if (! canEdit (ofSources))
            return picked;

        const auto& g = groupsOf (ofSources);
        for (int s = 0; s < activeCount (ofSources); ++s)
        {
            const auto pos = position ({ ofSources, s });
            if (inside.contains (toView (pos.x, pos.y)))
                for (const int member : g.membersOf (s, activeCount (ofSources)))
                    picked.push_back (member);
        }
        return picked;
    };

    // The rectangle extends a selection of the kind it holds; otherwise it takes the sources, or the speakers if no source is inside.
    bool ofSources = true;
    std::vector<int> picked;
    if (! marqueeBase.empty())
    {
        ofSources = ! marqueeBaseIsSpeakers;
        picked = marqueeBase;
        const auto more = pick (ofSources);
        picked.insert (picked.end(), more.begin(), more.end());
    }
    else
    {
        picked = pick (true);
        if (picked.empty())
        {
            picked = pick (false);
            ofSources = false;
        }
    }
    setSelectionOf (ofSources, std::move (picked));
}

bool FieldComponent::canEditVirtualSpeakers() const
{
    return processor.canEditVirtualSpeakers();
}

bool FieldComponent::addVirtualSpeakerAt (juce::Point<float> p)
{
    auto list = processor.getManualVirtualSpeakers();
    if (! canEditVirtualSpeakers() || (int) list.size() >= SpatialProcessor::kMaxVirtualSpeakers)
        return false;

    const auto pos = fromView (p);
    const float limit = (float) roomHalf();
    list.push_back ({ (double) juce::jlimit (-limit, limit, (float) pos.x), (double) juce::jlimit (-limit, limit, (float) pos.y) });
    processor.setManualVirtualSpeakers (list);
    refresh();
    return true;
}

bool FieldComponent::removeVirtualSpeaker (int index)
{
    auto list = processor.getManualVirtualSpeakers();
    if (! canEditVirtualSpeakers() || index < 0 || index >= (int) list.size())
        return false;

    list.erase (list.begin() + index);
    processor.setManualVirtualSpeakers (list);
    refresh();
    return true;
}

void FieldComponent::moveHandle (const Handle& h, juce::Point<float> p)
{
    if (h.isVirtual)
    {
        auto list = processor.getManualVirtualSpeakers();
        if (! canEditVirtualSpeakers() || h.index < 0 || h.index >= (int) list.size())
            return;

        const auto pos = fromView (p);
        const float limit = (float) roomHalf();
        list[(size_t) h.index] = { (double) juce::jlimit (-limit, limit, (float) pos.x), (double) juce::jlimit (-limit, limit, (float) pos.y) };
        processor.setManualVirtualSpeakers (list, false);   // a drag has its own change gesture (pressAt() .. release())
        refresh();
        return;
    }

    if (h.isSource ? ! processor.canEditSources() : ! processor.canEditSpeakers())
        return;

    const auto pos = fromView (p);
    const auto set = [this] (juce::RangedAudioParameter* prm, double v)
    {
        const float clamped = juce::jlimit (-(float) roomHalf(), (float) roomHalf(), (float) v);
        prm->setValueNotifyingHost (prm->convertTo0to1 (clamped));
    };

    set (parameter (h, 'x'), pos.x);
    set (parameter (h, 'y'), pos.y);
}

std::optional<FieldComponent::View> FieldComponent::fittedView() const
{
    const int m = activeSpeakers();
    if (m <= 0)
        return std::nullopt;

    double minX = 1e300, maxX = -1e300, minY = 1e300, maxY = -1e300;
    for (int i = 0; i < m; ++i)
    {
        const auto pos = position ({ false, i });
        minX = std::min (minX, pos.x);  maxX = std::max (maxX, pos.x);
        minY = std::min (minY, pos.y);  maxY = std::max (maxY, pos.y);
    }

    View v;
    v.centre = { 0.5 * (minX + maxX), 0.5 * (minY + maxY) };
    v.half = std::clamp (std::max (maxX - minX, maxY - minY) * 0.5 * 1.1 + 0.5, std::min (kMinHalf, roomHalf()), roomHalf());
    return v;
}

bool FieldComponent::canZoomIn() const
{
    return viewHalf > std::min (kMinHalf, roomHalf()) + 1e-6;
}

bool FieldComponent::canFocus() const
{
    const auto fit = fittedView();
    return fit && (std::abs (fit->half - viewHalf) > 1e-6 || std::abs (fit->centre.x - viewCentre.x) > 1e-6 || std::abs (fit->centre.y - viewCentre.y) > 1e-6);
}

void FieldComponent::focus()
{
    if (! canFocus())
        return;

    const auto fit = *fittedView();
    viewCentre = fit.centre;
    viewHalf = fit.half;
    repaint();
}

bool FieldComponent::canZoomOut() const
{
    return viewHalf < roomHalf() - 1e-6;
}

void FieldComponent::zoomIn()
{
    if (! canZoomIn())
        return;

    const double newHalf = std::max (std::min (kMinHalf, roomHalf()), viewHalf / kZoomStep);

    // On the way in to the speakers the view centres on them; closer than that it stays where it is.
    if (const auto fit = fittedView(); fit && viewHalf > fit->half + 1e-9)
    {
        const double fraction = std::min (1.0, (viewHalf - newHalf) / (viewHalf - fit->half));
        viewCentre += (fit->centre - viewCentre) * fraction;
    }
    viewHalf = newHalf;
    repaint();
}

void FieldComponent::zoomOut()
{
    if (! canZoomOut())
        return;

    const double fullHalf = roomHalf();
    const double newHalf = std::min (fullHalf, viewHalf * kZoomStep);
    const double fraction = (newHalf - viewHalf) / (fullHalf - viewHalf); // how far to the full view
    viewCentre = viewCentre * (1.0 - fraction);
    viewHalf = newHalf;
    if (viewHalf >= fullHalf - 1e-9)
        viewCentre = {};
    repaint();
}

void FieldComponent::timerCallback()
{
    const int n = activeSources(), m = activeSpeakers();

    size_t hash = std::hash<int> {} (n * 1000 + m);
    const auto mix = [&] (double v) { hash = hash * 1000003u ^ std::hash<double> {} (v); };

    // A new room size shows the whole room again.
    if (! juce::approximatelyEqual (roomHalf(), lastRoomHalf))
    {
        lastRoomHalf = roomHalf();
        viewHalf = lastRoomHalf;
        viewCentre = {};
    }
    mix (lastRoomHalf);
    mix ((double) viewPlane);
    if (processor.usesHeight())
        for (int i = 0; i < 64; ++i)
        {
            mix (processor.getHeight (false, i) + 7.0);
            mix (processor.getHeight (true, i) - 7.0);
        }
    mix (processor.getCoordinateMode() == SpatialProcessor::CoordinateMode::Polar ? 1.0 : 0.0);   // the grid follows the mode
    mix (processor.canEditSources() ? 1.0 : 0.0);                                                // a kind on View recedes
    mix (processor.canEditSpeakers() ? 2.0 : 0.0);
    mix (overlayStateKey());
    const auto test = processor.getTestSignal();
    mix ((double) test.kind * 100.0 + test.index);
    for (int i = 0; i < 64; ++i)   // the channel labels are drawn with the handles
        mix ((double) (processor.getLabel (false, i) + "|" + processor.getLabel (true, i)).hashCode());

    excludedSpeakers = processor.getExcludedSpeakers();

    for (int i = 0; i < m; ++i)
    {
        const auto pos = position ({ false, i });
        mix (pos.x);
        mix (pos.y);
        mix (excludedSpeakers[(size_t) i] ? 1.0 : 0.0);
        mix (spkMuteRaw[(size_t) i]->load() + 2.0 * spkSoloRaw[(size_t) i]->load());
    }
    for (int i = 0; i < n; ++i)
    {
        const auto pos = position ({ true, i });
        mix (pos.x);
        mix (pos.y);
        mix (getSpread (i));
        mix (srcMuteRaw[(size_t) i]->load() + 2.0 * srcSoloRaw[(size_t) i]->load());
    }

    const auto currentGroups = processor.getSourceGroups();
    if (! (currentGroups == groups))
    {
        groups = currentGroups;
        notifySelectionChanged();
    }
    for (int i = 0; i < n; ++i)
        mix ((double) groups.groupOf (i));

    const auto currentSpeakerGroups = processor.getSpeakerGroups();
    if (! (currentSpeakerGroups == speakerGroups))
    {
        speakerGroups = currentSpeakerGroups;
        notifySelectionChanged();
    }
    for (int i = 0; i < m; ++i)
        mix (5000.0 + (double) speakerGroups.groupOf (i));
    for (const int s : selection)
        mix ((selectionIsSpeakers ? 3000.0 : 1000.0) + s);
    if (marquee)
        mix (marquee->getWidth() + marquee->getHeight());

    // Sources or speakers that are no longer in use can not stay selected.
    if (! selection.empty() && selection.back() >= activeCount (! selectionIsSpeakers))
        setSelectionOf (! selectionIsSpeakers, selection);

    virtualSpeakers = processor.getVirtualSpeakers();
    mix ((double) processor.getVirtualMode());
    for (const auto& v : virtualSpeakers)
    {
        mix (v.position.x);
        mix (v.position.y);
        mix (v.strength);
    }

    updateOverlay (processor.getIncludedSpeakers(), virtualSpeakers);

    // A meter that is off still empties the peak holders, so that switching it on does not show the loudest moment since it was last on.
    for (int i = 0; i < kMaxChannels; ++i)
    {
        if (! showSourceLevels)
            processor.takeInputPeak (i);
        if (! showSpeakerLevels)
            processor.takeOutputPeak (i);
    }

    if (showSourceLevels || showSpeakerLevels)
    {
        // Peak levels on a -60..0 dB scale: they rise at once and fall by 0.05 of the
        // scale per tick; a speaker's hold mark stays for 1 s and then falls with the level.
        const auto toScale = [] (float peak, float rangeDb) { return juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (peak, -rangeDb) + rangeDb) / rangeDb); };
        for (int s = 0; showSourceLevels && s < kMaxChannels; ++s)
        {
            const float peak = processor.takeInputPeak (s);
            sourceLevels[(size_t) s] = s < n ? std::max (toScale (peak, kSourceMeterRangeDb), sourceLevels[(size_t) s] - 0.05f) : 0.0f;
        }
        for (int i = 0; showSpeakerLevels && i < kMaxChannels; ++i)
        {
            const float level = toScale (processor.takeOutputPeak (i), kSpeakerMeterRangeDb);
            auto& shown = speakerLevels[(size_t) i];
            shown = i < m ? std::max (level, shown - 0.05f) : 0.0f;
            if (shown >= speakerHold[(size_t) i])
            {
                speakerHold[(size_t) i] = shown;
                speakerHoldTicks[(size_t) i] = 30;
            }
            else if (speakerHoldTicks[(size_t) i] > 0)
                --speakerHoldTicks[(size_t) i];
            else
                speakerHold[(size_t) i] = std::max (shown, speakerHold[(size_t) i] - 0.05f);
        }
        for (int i = 0; i < kMaxChannels; ++i)
        {
            mix (std::round (64.0 * sourceLevels[(size_t) i]));
            mix (std::round (64.0 * speakerLevels[(size_t) i]));
            mix (std::round (64.0 * speakerHold[(size_t) i]));
        }
    }

    if (hash != lastStateHash)
    {
        lastStateHash = hash;
        repaint();
    }
}

void FieldComponent::paint (juce::Graphics& g)
{
    const auto plane = planeBounds();

    g.setColour (colours::panel);
    g.fillRoundedRectangle (plane, 12.0f);

    // The grid follows the coordinate mode: straight x, y lines, or range rings around the listener with a spoke every
    // 30 degrees. The spacing follows the zoom: 2 m for the default room.
    const double ringStep = niceStepBelow (viewHalf / 4.0);
    // Rings and spokes are about the listener seen from above; the side and back views always have straight lines.
    const bool polar = viewPlane == Plane::Top && processor.getCoordinateMode() == SpatialProcessor::CoordinateMode::Polar;
    const auto formatMetres = [] (double v) { return juce::String (v, juce::approximatelyEqual (std::fmod (std::abs (v), 1.0), 0.0) ? 0 : 1) + " m"; };

    g.saveState();
    {
        juce::Path clip;
        clip.addRoundedRectangle (plane, 12.0f);
        g.reduceClipRegion (clip);
    }

    const auto origin = toView (0.0, 0.0);
    const double pixelsPerMetreOfView = (double) plane.getWidth() / (2.0 * viewHalf);
    const double reach = std::hypot (std::abs (viewCentre.x) + viewHalf, std::abs (viewCentre.y) + viewHalf);   // farthest visible distance

    g.setFont (uiFont (11.0f));

    if (! polar)
    {
        // Lines of constant x, labelled along the bottom edge, and of constant y, labelled along the left one.
        // The two axes through the listener are a little stronger.
        const auto label = [&] (double metres, juce::Rectangle<float> box, juce::Justification just)
        {
            g.setColour (colours::muted.withAlpha (0.8f));
            g.drawText (formatMetres (metres), box, just);
        };

        for (long k = (long) std::ceil ((viewCentre.x - viewHalf) / ringStep); (double) k * ringStep <= viewCentre.x + viewHalf; ++k)
        {
            const float x = toView ((double) k * ringStep, 0.0).x;
            g.setColour (k == 0 ? colours::line.brighter (0.12f) : colours::grid);
            g.drawLine (x, plane.getY(), x, plane.getBottom(), 1.0f);
            if (x > plane.getX() + 40.0f && x < plane.getRight() - 24.0f)   // clear of the y labels
                label ((double) k * ringStep, { x + 4.0f, plane.getBottom() - 17.0f, 50.0f, 13.0f }, juce::Justification::left);
        }

        for (long k = (long) std::ceil ((viewCentre.y - viewHalf) / ringStep); (double) k * ringStep <= viewCentre.y + viewHalf; ++k)
        {
            const float y = toView (0.0, (double) k * ringStep).y;
            g.setColour (k == 0 ? colours::line.brighter (0.12f) : colours::grid);
            g.drawLine (plane.getX(), y, plane.getRight(), y, 1.0f);
            if (y > plane.getY() + 24.0f && y < plane.getBottom() - 24.0f)
                label ((double) k * ringStep, { plane.getX() + 6.0f, y - 15.0f, 50.0f, 13.0f }, juce::Justification::left);
        }
    }
    else
    {
        for (long n = 1; (double) n * ringStep <= reach + 1e-9; ++n)
        {
            const double r = (double) n * ringStep;
            const float radius = (float) (r * pixelsPerMetreOfView);
            g.setColour (colours::grid);
            g.drawEllipse (origin.x - radius, origin.y - radius, 2.0f * radius, 2.0f * radius, 1.0f);

            // Labelled on the 45 degree diagonal to the front right: speakers and sources often sit on the axes.
            const auto at = toView (r * 0.70710678, r * 0.70710678);
            if (plane.reduced (8.0f, 24.0f).contains (at))
            {
                g.setColour (colours::muted.withAlpha (0.8f));
                g.drawText (formatMetres (r), juce::Rectangle<float> (at.x + 4.0f, at.y - 15.0f, 50.0f, 13.0f), juce::Justification::left);
            }
        }

        // Spokes. Azimuth is counter-clockwise from the front.
        for (int deg = 0; deg < 360; deg += 30)
        {
            const double a = deg * juce::MathConstants<double>::pi / 180.0;
            const double dx = -std::sin (a), dy = std::cos (a);   // plane direction (x right, y front)
            const auto end = toView (dx * reach, dy * reach);
            g.setColour (colours::grid);
            g.drawLine (origin.x, origin.y, end.x, end.y, 1.0f);

            // Label where the spoke leaves the visible plane (slab method on the view rectangle).
            const double vx = dx, vy = -dy;   // view direction (y grows downwards)
            double tMax = 1e9;
            if (std::abs (vx) > 1e-9)
                tMax = std::min (tMax, std::max (((double) plane.getX() - origin.x) / vx, ((double) plane.getRight() - origin.x) / vx));
            if (std::abs (vy) > 1e-9)
                tMax = std::min (tMax, std::max (((double) plane.getY() - origin.y) / vy, ((double) plane.getBottom() - origin.y) / vy));

            if (deg != 0 && tMax > 0.0 && tMax < 1e8)   // "FRONT" stands at 0
            {
                const double t = tMax - 18.0;
                const juce::Point<float> at ((float) (origin.x + vx * t), (float) (origin.y + vy * t));
                if (plane.contains (at))
                {
                    g.setColour (colours::muted.withAlpha (0.8f));
                    g.drawText (juce::String ((int) wrapAzimuth ((double) deg)) + juce::String (juce::CharPointer_UTF8 ("\xc2\xb0")),
                                juce::Rectangle<float> (34.0f, 13.0f).withCentre (at), juce::Justification::centred);
                }
            }
        }
    }

    g.setColour (colours::muted);
    g.setFont (uiFont (11.0f).withExtraKerningFactor (0.12f));
    g.drawText (viewPlane == Plane::Top ? "FRONT" : "UP", juce::Rectangle<float> (plane.getCentreX() - 30.0f, plane.getY() + 7.0f, 60.0f, 14.0f), juce::Justification::centred);
    if (viewPlane != Plane::Top)
        g.drawText (viewPlane == Plane::Side ? "FRONT" : "RIGHT", juce::Rectangle<float> (plane.getRight() - 68.0f, toView (0.0, 0.0).y - 18.0f, 60.0f, 14.0f),
                    juce::Justification::centredRight);

    const int n = activeSources(), m = activeSpeakers();

    // What the plugin draws under everything else (TriPan: the triangulation).
    paintBackdrop (g);
    if (showOverlay)
        paintOverlay (g);

    // Groups: a soft band around the members of each group (the outline of the convex hull, widened), in the
    // group's colour, with its number above the top member. Speaker groups are drawn the same way in a neutral colour (speakers have none of their own).
    for (const bool ofSources : { true, false })
    {
        const auto& kindGroups = groupsOf (ofSources);
        const int count = ofSources ? n : m;
        for (int id = 1; id <= tlos::SourceGroups::kMaxGroupId; ++id)
        {
            if (kindGroups.sizeOf (id, count) < 2)
                continue;

            std::vector<Vec2> pts;
            std::vector<int> members;
            for (int s = 0; s < count; ++s)
                if (kindGroups.groupOf (s) == id)
                {
                    const auto pos = position ({ ofSources, s });
                    pts.push_back ({ pos.x, pos.y });
                    members.push_back (s);
                }

            const auto groupTint = ofSources ? sourceColour (members.front(), groups) : colours::output;
            const auto hull = tlos::convexHull (pts);
            juce::Path path;
            for (size_t i = 0; i < hull.size(); ++i)
            {
                const auto v = toView (hull[i].x, hull[i].y);
                if (i == 0) path.startNewSubPath (v); else path.lineTo (v);
            }
            if (hull.size() >= 3)
            {
                path.closeSubPath();
                g.setColour (groupTint.withAlpha (ofSources ? 0.08f : 0.05f));
                g.fillPath (path);
            }
            g.setColour (groupTint.withAlpha (ofSources ? 0.2f : 0.1f));
            g.strokePath (path, juce::PathStrokeType (30.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

            auto top = toView (hull.front().x, hull.front().y);
            for (const auto& h : hull)
            {
                const auto v = toView (h.x, h.y);
                if (v.y < top.y) top = v;
            }
            g.setColour (groupTint.withAlpha (ofSources ? 0.95f : 0.7f));
            g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
            g.drawText ("G" + juce::String (id), juce::Rectangle<float> (30.0f, 12.0f).withCentre ({ top.x, top.y - 27.0f }), juce::Justification::centred);
        }
    }

    // Spread: a semi-transparent circle around each source whose radius is its spread (in metres).
    // It is display only; mouse interaction happens in the inner circle of the source.
    {
        const float pixelsPerMetre = planeBounds().getWidth() / (float) (2.0 * viewHalf);
        for (int s = 0; s < n; ++s)
        {
            const double spread = getSpread (s);
            if (spread <= 1e-3)
                continue;

            const auto pos = position ({ true, s });
            const auto c = toView (pos.x, pos.y);
            const float radius = (float) spread * pixelsPerMetre;
            const auto circle = juce::Rectangle<float> (2.0f * radius, 2.0f * radius).withCentre (c);
            g.setColour (sourceColour (s, groups).withAlpha (0.08f));
            g.fillEllipse (circle);
            g.setColour (sourceColour (s, groups).withAlpha (0.45f));
            g.drawEllipse (circle, 1.2f);
        }
    }

    // What trim, mute and solo make of every source and speaker; a silenced one is drawn dimmed.
    ChannelGains channelGains;
    processor.getChannelGains (channelGains);

    // Focus: what the mouse is on decides what is drawn in full, for as long as it is there (a selection does not keep
    // it). A source (hovered or dragged, with its group) shows its links and, on every speaker it feeds, its share arc; a hovered or dragged speaker shows every
    // source that feeds it. Everything else stays quiet: faint links at rest, where the plugin has them (showsLinksAtRest).
    std::vector<bool> focused ((size_t) n, false);
    const auto focusSource = [&] (int source)
    {
        for (int member : movingSet (source))
            if (member >= 0 && member < n)
                focused[(size_t) member] = true;
    };
    int focusSpeaker = -1;
    if (dragging && dragging->isSource)
        focusSource (dragging->index);
    else if (! dragging && hovered && hovered->isSource)
        focusSource (hovered->index);
    if (const auto& speakerHandle = dragging ? dragging : hovered; speakerHandle && ! speakerHandle->isSource && ! speakerHandle->isVirtual)
        focusSpeaker = speakerHandle->index;
    const bool anyFocus = focusSpeaker >= 0 || std::find (focused.begin(), focused.end(), true) != focused.end();

    // What each source feeds. `feeds` collects the share on each speaker (for the arcs); the links are drawn faint first, then the ones in focus on top.
    std::vector<std::vector<std::pair<juce::Colour, float>>> feeds ((size_t) m);
    struct Link { int source; int channel; float gain; float level; bool inFocus; };   // level: how much of the source is heard at all (below 1 outside the layout)
    std::vector<Link> links;
    for (int s = 0; s < n; ++s)
    {
        const auto sp = position ({ true, s });
        const auto gains = getLinkGains (s, { sp.x, sp.y }, getSpread (s));
        const auto firstLink = links.size();
        float power = 0.0f;

        for (int i = 0; i < gains.count; ++i)
        {
            const int channel = gains.speaker[(size_t) i];
            const float gain = std::min (gains.gain[(size_t) i] * channelGains.sources[(size_t) s] * channelGains.speakers[(size_t) channel], 1.0f);
            if (gain < 0.002f)
                continue;

            power += gain * gain;
            const bool inFocus = focusSpeaker >= 0 ? channel == focusSpeaker : focused[(size_t) s];
            if (inFocus && channel < m)
                feeds[(size_t) channel].push_back ({ sourceColour (s, groups), gain });
            links.push_back ({ s, channel, gain, 1.0f, inFocus });
        }

        const float level = std::min (1.0f, std::sqrt (power));   // 1 inside the layout, less outside it (and with trim or mute)
        for (auto k = firstLink; k < links.size(); ++k)
            links[k].level = level;
    }

    if (showLinks)
        for (const bool pass : { false, true })
            for (const auto& l : links)
            {
                if (l.inFocus != pass || (! pass && ! showsLinksAtRest()))
                    continue;

                const auto from = position ({ true, l.source }), to = position ({ false, l.channel });
                juce::Path link;
                link.startNewSubPath (toView (from.x, from.y));
                link.lineTo (toView (to.x, to.y));
                const auto colour = sourceColour (l.source, groups);
                const float strength = 0.15f + 0.85f * l.level;   // a source that is heard less (outside the layout) has fainter links
                if (pass)
                {
                    g.setColour (colour.withAlpha (0.85f * strength));
                    g.strokePath (link, juce::PathStrokeType (0.8f + 6.0f * l.gain * l.gain, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
                }
                else
                {
                    g.setColour (colour.withAlpha ((anyFocus ? 0.10f : 0.22f) * strength));
                    g.strokePath (link, juce::PathStrokeType (0.8f));
                }
            }

    for (int s = 0; showLinks && s < n; ++s)
        if (focused[(size_t) s] && channelGains.sources[(size_t) s] > 0.0f)
        {
            const auto sp = position ({ true, s });
            paintSourceFocus (g, { sp.x, sp.y }, getSpread (s), sourceColour (s, groups));
        }

    // Level meters: an arc from the top, clockwise, as long as the level (-60..0 dB for sources, -48..0 dB for speakers). The colour is the
    // meter's own below -12 dB (green for speakers, azure for sources, so the two can be told apart), amber above -12 dB, red above -3 dB.
    const auto levelColour = [] (float level, float rangeDb, juce::Colour base)
    {
        return level > 1.0f - 3.0f / rangeDb ? juce::Colour (0xffff5a5a) : level > 1.0f - 12.0f / rangeDb ? juce::Colour (0xffe6b450) : base;
    };
    const auto drawRing = [&] (juce::Point<float> c, float radius, float level, float hold, float thickness, float rangeDb, juce::Colour base)
    {
        g.setColour (colours::line);
        g.drawEllipse (juce::Rectangle<float> (2.0f * radius, 2.0f * radius).withCentre (c), thickness);
        if (level > 0.004f)
        {
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, radius, radius, 0.0f, 0.0f, level * juce::MathConstants<float>::twoPi, true);
            g.setColour (levelColour (level, rangeDb, base));
            g.strokePath (arc, juce::PathStrokeType (thickness));
        }
        if (hold > 0.02f)
        {
            const float angle = hold * juce::MathConstants<float>::twoPi;
            const auto tip = c.getPointOnCircumference (radius, angle);
            g.setColour (levelColour (hold, rangeDb, base));
            g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (tip));
        }
    };

    // A ring round whatever the test signal is on.
    if (const auto test = processor.getTestSignal(); test.kind != TestTarget::Kind::None)
    {
        const bool source = test.kind == TestTarget::Kind::Source;
        if (test.index < (source ? n : m))
        {
            const auto pos = position ({ source, test.index });
            g.setColour (colours::testOn);
            g.drawEllipse (juce::Rectangle<float> (34.0f, 34.0f).withCentre (toView (pos.x, pos.y)), 2.5f);
        }
    }

    for (int i = 0; showSpeakerLevels && i < m; ++i)
    {
        const auto pos = position ({ false, i });
        drawRing (toView (pos.x, pos.y), 23.0f, speakerLevels[(size_t) i], speakerHold[(size_t) i], 3.0f, kSpeakerMeterRangeDb, juce::Colour (0xff5fd38d));
    }
    for (int s = 0; showSourceLevels && s < n; ++s)
    {
        const auto pos = position ({ true, s });
        drawRing (toView (pos.x, pos.y), 21.0f, sourceLevels[(size_t) s], 0.0f, 2.0f, kSourceMeterRangeDb, juce::Colour (0xff49b6ff));
    }

    // A mute or solo badge at the upper right of a disc.
    const auto drawBadge = [&] (juce::Point<float> c, bool muted)
    {
        const auto badge = juce::Rectangle<float> (12.0f, 12.0f).withCentre (c.translated (11.0f, -11.0f));
        g.setColour (colours::output);
        g.fillRoundedRectangle (badge, 3.0f);
        g.setColour (colours::background);
        g.setFont (uiFont (9.0f, true));
        g.drawText (muted ? "M" : "S", badge, juce::Justification::centred);
    };

    // Speakers: numbered squares (sharp corners) in greys, so that only sources carry a colour and the shape alone tells them from the
    // round sources. Speakers set to View recede; one that a source in focus feeds is a little lighter.
    for (const int i : drawingOrder (false, m, false))
    {
        const auto pos = position ({ false, i });
        const auto c = toView (pos.x, pos.y);
        const bool locked = ! processor.canEditSpeakers();
        const bool hot = ! locked && ((hovered && ! hovered->isSource && ! hovered->isVirtual && hovered->index == i)
                                      || (dragging && ! dragging->isSource && ! dragging->isVirtual && dragging->index == i));
        const auto box = juce::Rectangle<float> (kSpeakerSide, kSpeakerSide).withCentre (c);
        if (isSelected (false, i)) // selected
        {
            g.setColour (colours::text);
            g.drawRect (box.expanded (5.0f), 1.5f);
        }
        const bool excluded = excludedSpeakers[(size_t) i];
        const bool muted = spkMuteRaw[(size_t) i]->load() >= 0.5f, soloed = spkSoloRaw[(size_t) i]->load() >= 0.5f;
        const float alpha = (! excluded && channelGains.speakers[(size_t) i] <= 0.0f ? 0.35f : 1.0f) * (locked ? kLockedSpeakerAlpha : 1.0f)
                            * behind ({ false, i }); // silenced, locked or behind the plane: dimmed

        const auto& share = feeds[(size_t) i];
        float power = 0.0f;
        for (const auto& [colour, gain] : share)
            power += gain * gain;

        // The share arcs: 270 degrees are a full signal, split between the sources by their part of the power.
        constexpr float sweep = juce::MathConstants<float>::pi * 1.5f;
        float angle = -juce::MathConstants<float>::pi * 0.75f;
        for (const auto& [colour, gain] : share)
        {
            const float span = sweep * gain * gain / std::max (1.0f, power) * std::min (1.0f, std::sqrt (power));
            if (span > 0.05f)
            {
                juce::Path arc;
                arc.addCentredArc (c.x, c.y, 17.0f, 17.0f, 0.0f, angle, angle + span, true);
                g.setColour (colour);
                g.strokePath (arc, juce::PathStrokeType (4.0f));
            }
            angle += span;
        }

        if (excluded) // not part of the panning: hollow, struck through
        {
            g.setColour (colours::panel);
            g.fillRect (box);
            g.setColour ((hot ? colours::text : colours::muted).withAlpha (alpha));
            g.drawRect (box, 1.5f);
            g.drawLine (box.getX() + 4.0f, box.getBottom() - 4.0f, box.getRight() - 4.0f, box.getY() + 4.0f, 1.5f);
        }
        else
        {
            const bool lit = highlightsFedSpeakers() && ! share.empty();
            g.setColour ((lit ? colours::speakerFed : colours::panel).withAlpha (alpha));
            g.fillRect (box);
            g.setColour (hot ? colours::text : (lit ? colours::muted : colours::speakerRim).withAlpha (alpha));
            g.drawRect (box, 1.5f);
            g.setColour ((lit ? colours::text : colours::muted).withAlpha (alpha));
            g.setFont (uiFont (10.5f, true));
            g.drawText (juce::String (i + 1), box, juce::Justification::centred);
        }

        if (soloed || muted)
            drawBadge (c, muted);

        // The channel's name under the square, in the gap of the share arcs.
        if (const auto label = processor.getLabel (true, i); label.isNotEmpty())
        {
            g.setColour (colours::muted.withAlpha (alpha));
            g.setFont (uiFont (10.0f, true));
            g.drawText (label, juce::Rectangle<float> (44.0f, 12.0f).withCentre ({ c.x, c.y + 18.0f }), juce::Justification::centred);
        }
    }

    // Virtual speakers: dashed rings. They are not outputs; their gain goes to the real speakers around them.
    for (int i = 0; i < (int) virtualSpeakers.size(); ++i)
    {
        // Automatic virtual speakers fade in and out with their strength; manual ones are always solid.
        const float strength = (float) juce::jlimit (0.15, 1.0, virtualSpeakers[(size_t) i].strength);
        const auto c = toView (virtualSpeakers[(size_t) i].position.x, virtualSpeakers[(size_t) i].position.y);
        const bool hot = (hovered && hovered->isVirtual && hovered->index == i) || (dragging && dragging->isVirtual && dragging->index == i);
        const auto disc = juce::Rectangle<float> (20.0f, 20.0f).withCentre (c);
        g.setColour (colours::panel.withAlpha (0.85f * strength));
        g.fillEllipse (disc);

        juce::Path ring, dashed;
        ring.addEllipse (disc);
        const float dashes[] { 3.0f, 2.5f };
        juce::PathStrokeType (hot ? 2.0f : 1.3f).createDashedStroke (dashed, ring, dashes, 2);
        g.setColour ((hot ? colours::text : colours::muted).withAlpha (strength));
        g.fillPath (dashed);
        g.setFont (uiFont (9.0f, true));
        g.drawText ("v" + juce::String (i + 1), disc, juce::Justification::centred);
    }

    // Sources: numbered discs in their colour.
    for (const int s : drawingOrder (true, n, false))
    {
        const auto pos = position ({ true, s });
        const auto c = toView (pos.x, pos.y);
        const bool hot = (hovered && hovered->isSource && hovered->index == s) || (dragging && dragging->isSource && dragging->index == s);
        const auto disc = juce::Rectangle<float> (2.0f * kSourceRadius, 2.0f * kSourceRadius).withCentre (c);
        if (isSelected (true, s)) // selected
        {
            g.setColour (colours::text);
            g.drawEllipse (disc.expanded (5.0f), 1.5f);
        }
        const bool muted = srcMuteRaw[(size_t) s]->load() >= 0.5f, soloed = srcSoloRaw[(size_t) s]->load() >= 0.5f;
        const bool locked = ! processor.canEditSources();                  // sources on View recede, a little
        const float alpha = (channelGains.sources[(size_t) s] <= 0.0f ? 0.35f : 1.0f) * (locked ? kLockedSourceAlpha : 1.0f) * behind ({ true, s }); // silenced, locked or behind: dimmed
        g.setColour (sourceColour (s, groups).withAlpha (alpha));
        g.fillEllipse (disc);
        g.setColour (hot && ! locked ? colours::text : colours::background);
        g.drawEllipse (disc, 2.0f);
        g.setColour (colours::background.withAlpha (alpha));
        g.setFont (uiFont (12.0f, true));
        g.drawText (juce::String (s + 1), disc, juce::Justification::centred);

        if (soloed || muted)
            drawBadge (c, muted);

        if (const auto label = processor.getLabel (false, s); label.isNotEmpty())
        {
            g.setColour (colours::muted);
            g.setFont (uiFont (10.0f, true));
            g.drawText (label, juce::Rectangle<float> (44.0f, 12.0f).withCentre ({ c.x, c.y + kSourceRadius + 7.0f }), juce::Justification::centred);
        }
    }

    // While a vertical drag is going on, show its value: next to the circle for spread, at the centre of gravity
    // of the group for scale and rotation.
    if (dragging && ! dragging->isVirtual && dragMode != DragMode::Move && dragMode != DragMode::MoveOne)
    {
        juce::String text;
        juce::Point<float> c;

        if (draggingSpread)
        {
            const auto pos = position (*dragging);
            c = toView (pos.x, pos.y);
            c.y += (float) getSpread (dragging->index) * planeBounds().getWidth() / (float) (2.0 * viewHalf) + 14.0f;
            text = "spread " + juce::String (getSpread (dragging->index), 2) + " m";
        }
        else
        {
            c = toView (dragCentre.x, dragCentre.y);
            c.y += 16.0f;
            text = dragMode == DragMode::Scale ? "scale " + juce::String (juce::roundToInt (dragScale * 100.0)) + " %"
                                               : "rotate " + juce::String (dragAngle * 180.0 / juce::MathConstants<double>::pi, 1) + juce::String (juce::CharPointer_UTF8 ("\xc2\xb0"));
            if (dragMode == DragMode::Rotate && dragSources.size() == 1 && ! dragAngles.empty())
            {
                // One on its own: its orientation, below it.
                const auto& a = dragAngles.front();
                c.y += 14.0f;
                text = "yaw " + juce::String (a.parameter->convertFrom0to1 (a.parameter->getValue()), 1) + juce::String (juce::CharPointer_UTF8 ("\xc2\xb0"));
            }
            else
            {
                g.setColour (juce::Colours::white.withAlpha (0.8f));
                g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ c.x, c.y - 16.0f }));
            }
        }

        const auto label = juce::Rectangle<float> (90.0f, 16.0f).withCentre (c);
        g.setColour (colours::knob.withAlpha (0.95f));
        g.fillRoundedRectangle (label, 3.0f);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (text, label, juce::Justification::centred);
    }

    // While a source, speaker or virtual speaker is being moved, show its position next to it.
    if (dragging && ! draggingSpread && (dragMode == DragMode::Move || dragMode == DragMode::MoveOne))
    {
        const auto pos = position (*dragging);
        const auto c = toView (pos.x, pos.y) + juce::Point<float> (0.0f, 26.0f);
        const auto label = juce::Rectangle<float> (200.0f, 16.0f).withCentre (c);
        g.setColour (colours::knob.withAlpha (0.95f));
        g.fillRoundedRectangle (label, 3.0f);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (positionText (*dragging), label, juce::Justification::centred);
    }

    if (marquee)
    {
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRect (*marquee);
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.drawRect (*marquee, 1.0f);
    }

    g.restoreState();
}

void FieldComponent::pressAt (juce::Point<float> p, const juce::ModifierKeys& mods)
{
    dragging = findHandleAt (p);
    draggingSpread = false;
    dragSources.clear();
    dragStart.clear();
    dragAngles.clear();
    marquee.reset();
    groups = processor.getSourceGroups();
    speakerGroups = processor.getSpeakerGroups();
    if (isShowing())
        grabKeyboardFocus();

    if (! dragging)
    {
        // A source or speaker on View can be selected, to read its values in the Selection card, but not moved.
        if (const auto locked = findHandleAt (p, true))
        {
            const bool ofSources = locked->isSource;
            const auto members = groupsOf (ofSources).membersOf (locked->index, activeCount (ofSources));
            auto next = mods.isShiftDown() && selectionIsSpeakers == ! ofSources ? selection : std::vector<int>();   // a selection holds one kind
            if (mods.isShiftDown() && isSelected (ofSources, locked->index))
                next.erase (std::remove_if (next.begin(), next.end(), [&] (int v) { return std::find (members.begin(), members.end(), v) != members.end(); }), next.end());
            else
                next.insert (next.end(), members.begin(), members.end());
            setSelectionOf (ofSources, std::move (next));
            repaint();
            return;
        }

        // A click on empty space always lets go of what is selected, also of what is only shown (View).
        if (! mods.isShiftDown() && planeBounds().contains (p))
            clearSelection();

        // Empty space: start a selection rectangle (sources or speakers must be editable). Shift extends the selection.
        if ((processor.canEditSources() || processor.canEditSpeakers()) && planeBounds().contains (p))
        {
            marqueeBase = mods.isShiftDown() ? selection : std::vector<int>();
            marqueeBaseIsSpeakers = mods.isShiftDown() && selectionIsSpeakers;
            marqueeOrigin = p;
            marquee = juce::Rectangle<float> (p, p);
        }
        return;
    }

    if (! dragging->isVirtual)
    {
        const bool ofSources = dragging->isSource;
        const int s = dragging->index;
        dragMode = dragModeFor (mods);
        draggingSpread = dragMode == DragMode::SpreadGroup || dragMode == DragMode::SpreadOne;

        if (draggingSpread && (! ofSources || ! processor.usesSpread()))   // only sources have a spread, and the plugin may have no use for it
        {
            draggingSpread = false;
            dragging.reset();
            return;
        }

        if (dragMode == DragMode::Move)
        {
            const auto members = groupsOf (ofSources).membersOf (s, activeCount (ofSources));
            if (mods.isShiftDown()) // add or remove the handle together with its group
            {
                auto next = selectionIsSpeakers == ! ofSources ? selection : std::vector<int>();   // a selection holds one kind
                if (isSelected (ofSources, s))
                    next.erase (std::remove_if (next.begin(), next.end(), [&] (int v) { return std::find (members.begin(), members.end(), v) != members.end(); }), next.end());
                else
                    next.insert (next.end(), members.begin(), members.end());
                setSelectionOf (ofSources, std::move (next));

                if (! isSelected (ofSources, s))
                {
                    dragging.reset(); // removed from the selection: nothing to drag
                    return;
                }
            }
            else if (! isSelected (ofSources, s))
            {
                setSelectionOf (ofSources, members);
            }
        }

        if (draggingSpread)
        {
            // The spread keeps its value at the press and then follows the vertical movement of the mouse.
            lastSpreadDragY = p.y;
            dragSources = dragMode == DragMode::SpreadOne ? std::vector<int> { s } : movingSet (s);
            for (const int member : dragSources)
                srcSpreadP[(size_t) member]->beginChangeGesture();
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
            repaint();
            return;
        }

        dragSources = dragMode == DragMode::MoveOne ? std::vector<int> { s } : movingSetFor (ofSources, s);

        const auto columnsOfKind = ofSources ? processor.getSourceColumns() : processor.getSpeakerColumns();
        const bool turns = std::any_of (columnsOfKind.begin(), columnsOfKind.end(), [] (const auto& c) { return c.isAngle; });

        if ((dragMode == DragMode::Scale || (dragMode == DragMode::Rotate && ! turns)) && dragSources.size() < 2)
        {
            // Nothing to scale or rotate: a single handle has no shape, and no orientation to turn.
            dragging.reset();
            dragSources.clear();
            dragMode = DragMode::Move;
            return;
        }

        for (const int member : dragSources)
        {
            const auto pos = position ({ ofSources, member });
            dragStart.push_back ({ pos.x, pos.y });
            parameter ({ ofSources, member }, 'x')->beginChangeGesture();
            parameter ({ ofSources, member }, 'y')->beginChangeGesture();
        }

        if (dragMode == DragMode::Scale || dragMode == DragMode::Rotate)
        {
            dragCentre = tlos::centroid (dragStart);
            dragScale = 1.0;
            dragAngle = 0.0;
            lastSpreadDragY = p.y;

            if (dragMode == DragMode::Rotate && dragSources.size() == 1 && ! isSelected (ofSources, s))
                setSelectionOf (ofSources, { s });   // so that the Selection card shows what is being turned

            if (dragMode == DragMode::Rotate) // orientations (a microphone's yaw) turn with the group
                for (const auto& column : ofSources ? processor.getSourceColumns() : processor.getSpeakerColumns())
                    if (column.isAngle)
                        for (const int member : dragSources)
                            if (auto* prm = processor.getValueTreeState().getParameter (column.idFor (member)))
                            {
                                dragAngles.push_back ({ prm, (double) prm->convertFrom0to1 (prm->getValue()), column.minimum, column.maximum });
                                prm->beginChangeGesture();
                            }
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
            repaint();
            return;
        }

        const auto grabbed = position (*dragging);
        dragGrabStart = { grabbed.x, grabbed.y };
        moveSelectionTo (p);
        repaint();
        return;
    }

    processor.beginVirtualSpeakerGesture (dragging->index);
    moveHandle (*dragging, p);
    repaint();
}

void FieldComponent::dragTo (juce::Point<float> p)
{
    if (marquee)
    {
        marquee = juce::Rectangle<float> (marqueeOrigin, p);
        updateMarqueeSelection();
        repaint();
        return;
    }

    if (! dragging)
        return;

    if (draggingSpread)
    {
        // Up = more spread, down = less; one pixel is the same distance as on the pad (so the top of the
        // circle follows the mouse). Applied step by step and limited at every step, which means there is
        // no "dead zone" after dragging beyond 0 or the maximum. A group changes by the same amount, as far
        // as every member can follow.
        const double metresPerPixel = 2.0 * viewHalf / (double) planeBounds().getWidth();
        const double wanted = (double) (lastSpreadDragY - p.y) * metresPerPixel;
        lastSpreadDragY = p.y;

        std::vector<double> current;
        for (const int member : dragSources)
            current.push_back (getSpread (member));

        const double change = tlos::clampSpreadChange (current, wanted, (double) params::kMaxSpread);
        for (size_t i = 0; i < dragSources.size(); ++i)
            setSpread (dragSources[i], current[i] + change);
    }
    else if (! dragging->isVirtual && (dragMode == DragMode::Scale || dragMode == DragMode::Rotate))
    {
        // Vertical drags, relative to the press and limited at every step (no dead zone at the limits).
        const double up = (double) (lastSpreadDragY - p.y);
        lastSpreadDragY = p.y;
        const double limit = roomHalf();

        auto result = dragStart;
        if (dragMode == DragMode::Scale)
        {
            const double highest = std::max (kMinScale, tlos::maxScaleFactor (dragStart, dragCentre, limit));
            dragScale = std::clamp (dragScale * std::exp (kScalePerPixel * up), kMinScale, highest);
            for (auto& q : result)
            {
                q.x = dragCentre.x + dragScale * (q.x - dragCentre.x);
                q.y = dragCentre.y + dragScale * (q.y - dragCentre.y);
            }
        }
        else
        {
            dragAngle = tlos::clampRotation (dragStart, dragCentre, dragAngle, dragAngle + up * kRotationPerPixel, limit);
            for (auto& q : result)
                q = tlos::rotateAbout (q, dragCentre, dragAngle);

            for (const auto& a : dragAngles)
            {
                double degrees = a.start + dragAngle * 180.0 / juce::MathConstants<double>::pi;
                const double turn = a.maximum - a.minimum;       // a full turn: 360 degrees
                while (degrees > a.maximum) degrees -= turn;
                while (degrees < a.minimum) degrees += turn;
                a.parameter->setValueNotifyingHost (a.parameter->convertTo0to1 ((float) degrees));
            }
        }

        if (canEdit (dragging->isSource))
            writeDragPositions (result);
        repaint();
    }
    else if (! dragging->isVirtual)
    {
        moveSelectionTo (p);
    }
    else
    {
        moveHandle (*dragging, p);
    }
}

void FieldComponent::release()
{
    if (marquee)
    {
        marquee.reset();
        marqueeBase.clear();
        repaint();
    }

    if (! dragging)
        return;

    if (draggingSpread)
    {
        for (const int member : dragSources)
            srcSpreadP[(size_t) member]->endChangeGesture();
    }
    else if (! dragging->isVirtual)
    {
        for (const int member : dragSources)
        {
            parameter ({ dragging->isSource, member }, 'x')->endChangeGesture();
            parameter ({ dragging->isSource, member }, 'y')->endChangeGesture();
        }
    }
    else
    {
        processor.endVirtualSpeakerGesture (dragging->index);
    }

    for (const auto& a : dragAngles)
        a.parameter->endChangeGesture();
    dragAngles.clear();

    dragging.reset();
    draggingSpread = false;
    dragMode = DragMode::Move;
    dragSources.clear();
    dragStart.clear();
    repaint();
}

void FieldComponent::doubleClickAt (juce::Point<float> p, const juce::ModifierKeys& mods)
{
    // Option + double-click on a source: reset its spread.
    if (isSpreadModifier (mods) && processor.usesSpread())
    {
        const auto h = findHandleAt (p);
        if (h && h->isSource)
        {
            // Option: everything that moves with the source; Option+Cmd: the source alone.
            const auto set = dragModeFor (mods) == DragMode::SpreadOne ? std::vector<int> { h->index } : movingSet (h->index);
            for (const int member : set)
            {
                srcSpreadP[(size_t) member]->beginChangeGesture();
                setSpread (member, 0.0);
                srcSpreadP[(size_t) member]->endChangeGesture();
            }
        }
        return;
    }

    // Manual virtual speakers: double-click one to delete it, or empty space to add one there.
    if (! canEditVirtualSpeakers())
        return;

    const auto h = findHandleAt (p);
    if (h && h->isVirtual)
        removeVirtualSpeaker (h->index);
    else if (! h && planeBounds().contains (p))
        addVirtualSpeakerAt (p);
}

void FieldComponent::toggleSwitch (const juce::String& parameterId)
{
    if (auto* parameter = processor.getValueTreeState().getParameter (parameterId))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->getValue() >= 0.5f ? 0.0f : 1.0f);
        parameter->endChangeGesture();
    }
}

void FieldComponent::toggleMute (const Handle& h)
{
    if (h.isVirtual || h.index < 0 || h.index >= tlos::kMaxChannels)
        return;

    toggleSwitch (h.isSource ? params::sourceMuteId (h.index) : params::speakerMuteId (h.index));
    refresh();
}

void FieldComponent::toggleSolo (const Handle& h)
{
    if (h.isVirtual || h.index < 0 || h.index >= tlos::kMaxChannels)
        return;

    toggleSwitch (h.isSource ? params::sourceSoloId (h.index) : params::speakerSoloId (h.index));
    refresh();
}

void FieldComponent::toggleExclude (int speaker)
{
    processor.setSpeakerExcluded (speaker, ! processor.isSpeakerExcluded (speaker));
    refresh();
}

void FieldComponent::toggleTest (const Handle& h)
{
    if (h.isVirtual || h.index < 0 || h.index >= tlos::kMaxChannels)
        return;

    const TestTarget target { h.isSource ? TestTarget::Kind::Source : TestTarget::Kind::Speaker, h.index };
    if (processor.getTestSignal() == target && ! processor.isTestingAll())
        processor.stopTestSignal();
    else
        processor.setTestSignal (target);
    refresh();
}

void FieldComponent::showHandleMenu (const Handle& h)
{
    if (h.isVirtual)
        return;

    const bool muted = (h.isSource ? srcMuteRaw : spkMuteRaw)[(size_t) h.index]->load() >= 0.5f;
    const bool soloed = (h.isSource ? srcSoloRaw : spkSoloRaw)[(size_t) h.index]->load() >= 0.5f;

    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    menu.addSectionHeader ((h.isSource ? juce::String ("Source ") : processor.getOutputNoun() + " ") + juce::String (h.index + 1));
    menu.addItem (1, "Mute", true, muted);
    menu.addItem (2, "Solo", true, soloed);
    if (! h.isSource)
        menu.addItem (3, "Exclude from panning", true, excludedSpeakers[(size_t) h.index]);
    menu.addSeparator();
    menu.addItem (4, "Test signal", true, processor.getTestSignal() == TestTarget { h.isSource ? TestTarget::Kind::Source : TestTarget::Kind::Speaker, h.index });

    menu.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<FieldComponent> (this), h] (int result)
    {
        if (safe == nullptr)
            return;

        if (result == 1) safe->toggleMute (h);
        if (result == 2) safe->toggleSolo (h);
        if (result == 3) safe->toggleExclude (h.index);
        if (result == 4) safe->toggleTest (h);
    });
}

void FieldComponent::mouseExit (const juce::MouseEvent&)
{
    if (hovered && ! dragging)
    {
        hovered.reset();
        repaint();
        if (onHintChanged)
            onHintChanged();
    }
}

void FieldComponent::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) // right-click: the menu of the source or speaker under the mouse, never a drag
    {
        if (const auto h = findHandleAt (e.position, true))
            showHandleMenu (*h);
        return;
    }

    pressAt (e.position, e.mods);
}
void FieldComponent::mouseDrag (const juce::MouseEvent& e)
{
    dragTo (e.position);
    if (onHintChanged)
        onHintChanged(); // the position in the heading follows the drag
}
void FieldComponent::mouseUp (const juce::MouseEvent&)           { release(); }
void FieldComponent::mouseDoubleClick (const juce::MouseEvent& e) { doubleClickAt (e.position, e.mods); }

void FieldComponent::mouseMove (const juce::MouseEvent& e)
{
    const auto h = findHandleAt (e.position);
    const bool changed = h.has_value() != hovered.has_value()
                      || (h && hovered && (h->isSource != hovered->isSource || h->isVirtual != hovered->isVirtual || h->index != hovered->index));
    hovered = h;
    if (changed && onHintChanged)
        onHintChanged();
    const auto mode = dragModeFor (e.mods);
    bool turning = false;
    if (h && ! h->isVirtual && mode == DragMode::Rotate)
        for (const auto& c : h->isSource ? processor.getSourceColumns() : processor.getSpeakerColumns())
            turning = turning || c.isAngle;
    const bool spreading = turning || (h && h->isSource && mode != DragMode::Move && mode != DragMode::MoveOne); // vertical drags
    setMouseCursor (spreading ? juce::MouseCursor::UpDownResizeCursor
                              : h ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    if (changed)
        repaint();
}
}
