#pragma once
#include <utility>
#include <vector>

namespace warp
{
// Factory presets. Each one is written for one sound goal (docs/presets.md), and only sets
// the parameters it needs: everything else goes back to its default. Held audio is never touched.
// reelBeats > 0: an empty reel records that many beats of its input right away. A reel that
// already holds audio keeps it.
struct Preset
{
    const char* name;
    const char* goal;
    std::vector<std::pair<const char*, float>> values;
    int reelBeats = 0;
};

inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list {
        {"INIT", "everything back to the start: the live input through WARP", {}, 0},
        {"LASER STUTTER", "a beat jumps between its own sixteenths but stays on the grid",
         {{"follow", 2}, {"align", 1}, {"seam", 3}, {"blend", 0}, {"smear", 0.12f},
          {"dPos", 0.5f}, {"dRate", 0}, {"dPitch", 0}, {"dSplice", -0.1f}, {"dFreeze", 0}, {"dBlend", 0}, {"dSmear", 0.35f}}, 0},
        {"DISCMAN BRAKE", "the disc runs at half speed, an octave down. morph X brakes it to a stop",
         {{"y", 0.625f}, {"blend", 0}, {"seam", 20}, {"smear", 0.1f},
          {"dPos", 0}, {"dRate", -0.125f}, {"dPitch", 0}, {"dSplice", 0.2f}, {"dFreeze", 0}, {"dBlend", 0}, {"dSmear", 0.3f}}, 0},
        {"BACKWARDS ECHO", "every phrase plays backwards and leaves a drifting echo behind",
         {{"y", 0.25f}, {"blend", 0}, {"seam", 30}, {"smear", 0.55f},
          {"dPos", 0.2f}, {"dRate", 0}, {"dPitch", 0}, {"dSplice", 0}, {"dFreeze", 0}, {"dBlend", 0}, {"dSmear", 0.35f}}, 0},
        {"ICE SHEET", "any input freezes into a still surface that keeps ringing after the input stops",
         {{"lvWarp", 0}, {"lvStretch", 1}, {"stretchIn", 0}, {"sFactor", 0.85f}, {"sWindow", 0.8f}, {"sSpread", 0.7f},
          {"dsFactor", 0.15f}, {"dsWindow", 0.2f}, {"dsSpread", 0.3f}}, 0},
        {"VOICE CHOIR", "one voice becomes a wide choir of grains, scattered in octaves and fifths",
         {{"lvWarp", 0}, {"lvReel", 1}, {"lvStretch", 0.7f}, {"reelIn", 0}, {"stretchIn", 5},
          {"rGene", 0.45f}, {"rSlide", 0.3f}, {"rSpeed", 0.75f}, {"rMorph", 0.95f}, {"rOrg", 0}, {"rSos", 1},
          {"drGene", -0.2f}, {"drSlide", 0.4f}, {"drSpeed", 0}, {"drMorph", 0.15f}, {"drOrg", 0.9f}, {"drSos", 0},
          {"sFactor", 0.6f}, {"sWindow", 0.7f}, {"sSpread", 0.9f}}, 8},
        {"TAPE GENES", "a beat is cut at its hits and one hit loops as a gene. REEL morph walks through the hits",
         {{"lvWarp", 0}, {"lvReel", 1}, {"reelIn", 0},
          {"rGene", 0.62f}, {"rSlide", 0}, {"rSpeed", 0.75f}, {"rMorph", 0.38f}, {"rOrg", 0.1f}, {"rSos", 1},
          {"drGene", -0.25f}, {"drSlide", 0.2f}, {"drSpeed", 0}, {"drMorph", 0.35f}, {"drOrg", 0.9f}, {"drSos", 0}}, 8},
        {"DISSOLVE", "the original stays audible but melts into a long smeared tail",
         {{"lvWarp", 0.75f}, {"lvStretch", 0.7f}, {"stretchIn", 1}, {"blend", 0}, {"smear", 0.45f},
          {"sFactor", 0.55f}, {"sWindow", 0.75f}, {"sSpread", 0.6f},
          {"dPos", 0}, {"dRate", 0}, {"dPitch", 0}, {"dSplice", 0}, {"dFreeze", 0}, {"dBlend", 0}, {"dSmear", 0.5f}}, 0},
        {"BROKEN DISC", "the reader walks through the disc and jumps in pitch like a failing drive",
         {{"follow", 1}, {"blend", 0}, {"seam", 2}, {"smear", 0.2f}, {"rateShift", -5},
          {"dPos", 0.6f}, {"dRate", -0.2f}, {"dPitch", 0.25f}, {"dSplice", -0.1f}, {"dFreeze", 0}, {"dBlend", 0}, {"dSmear", 0.3f}}, 0},
    };
    return list;
}
}
