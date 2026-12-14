// Included by Plugin.cpp after Processor, inside the plugin's private namespace.
// 0.5 editor: everything graphic is drawn pixel by pixel on a 640 x 410 grid and shown at x2
// with nearest neighbour scaling. Text is drawn crisp at full resolution on top.
namespace warpUI
{
constexpr int GW = 640, GH = 424;

namespace pal
{
constexpr uint32_t desk = 0xff0000aa, dot = 0xff3333cc, line = 0xff5555ff, soft = 0xffaaaaff,
                   win = 0xffc0c0c0, ink = 0xff000000, red = 0xffaa0000, white = 0xffffffff,
                   well = 0xffd0d0d0, chip = 0xffe6e6e6, face = 0xfff4f4f4, hub = 0xffe2e2e2,
                   lg = 0xffb4b4b4, grey = 0xff888888, dg = 0xff555555, cyan = 0xff00aaaa,
                   mag = 0xffaa00aa, green = 0xff00aa00, brown = 0xffaa5500;
}

struct Label
{
    String text;
    float x, y, size;
    uint32_t colour;
    bool inter;
    int align; // 0 left, 1 centre, 2 right
};

class Canvas
{
public:
    void clear() { std::fill(buf.begin(), buf.end(), pal::desk); labels.clear(); }

    void p(float x, float y, uint32_t c)
    {
        const auto xi = static_cast<int>(std::floor(x)), yi = static_cast<int>(std::floor(y));
        if (xi >= 0 && yi >= 0 && xi < GW && yi < GH) buf[static_cast<size_t>(yi * GW + xi)] = c;
    }
    static float bay(int x, int y)
    {
        static constexpr int b[16] {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
        return (static_cast<float>(b[(y & 3) * 4 + (x & 3)]) + 0.5f) / 16.0f;
    }
    void sh(float x, float y, float level, uint32_t c)
    {
        const auto xi = static_cast<int>(std::floor(x)), yi = static_cast<int>(std::floor(y));
        if (level > bay(xi, yi)) p(x, y, c);
    }
    void rect(int x, int y, int w, int h, uint32_t c)
    {
        for (int j = y; j < y + h; ++j)
            for (int i = x; i < x + w; ++i) p(static_cast<float>(i), static_cast<float>(j), c);
    }
    void srect(int x, int y, int w, int h, float level, uint32_t c)
    {
        for (int j = y; j < y + h; ++j)
            for (int i = x; i < x + w; ++i) sh(static_cast<float>(i), static_cast<float>(j), level, c);
    }
    void frame(int x, int y, int w, int h, uint32_t c)
    {
        for (int i = x; i < x + w; ++i) { px(i, y, c); px(i, y + h - 1, c); }
        for (int j = y; j < y + h; ++j) { px(x, j, c); px(x + w - 1, j, c); }
    }
    void line(float fx0, float fy0, float fx1, float fy1, uint32_t c, int dash = 0)
    {
        int x0 = static_cast<int>(fx0), y0 = static_cast<int>(fy0);
        const int x1 = static_cast<int>(fx1), y1 = static_cast<int>(fy1);
        const int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
        int e = dx + dy, n = 0;
        for (int guard = 0; guard < 4096; ++guard)
        {
            if (dash == 0 || (n % (dash * 2)) < dash) px(x0, y0, c);
            ++n;
            if (x0 == x1 && y0 == y1) break;
            const int e2 = 2 * e;
            if (e2 >= dy) { e += dy; x0 += sx; }
            if (e2 <= dx) { e += dx; y0 += sy; }
        }
    }
    void circ(int cx, int cy, int r, uint32_t c, bool fill)
    {
        for (int y = -r; y <= r; ++y)
            for (int x = -r; x <= r; ++x)
            {
                const auto d = std::hypot(static_cast<float>(x), static_cast<float>(y));
                if (fill ? d <= static_cast<float>(r) : (d <= static_cast<float>(r) && d > r - 1.2f))
                    px(cx + x, cy + y, c);
            }
    }
    void text(const String& s, float x, float y, float size, uint32_t c, bool inter = false, int align = 0)
    {
        // plain literals with "·" or ">" arrive byte-per-char; re-read them as UTF-8
        std::string bytes;
        bool narrow = true;
        for (auto ch : s)
        {
            if (ch > 255) { narrow = false; break; }
            bytes.push_back(static_cast<char>(ch));
        }
        narrow = narrow && CharPointer_UTF8::isValidString(bytes.data(), static_cast<int>(bytes.size()));
        labels.push_back({narrow ? String::fromUTF8(bytes.data(), static_cast<int>(bytes.size())) : s,
                          x, y, size, c, inter, align});
    }

    void present(Graphics& g)
    {
        {
            Image::BitmapData bd(image, Image::BitmapData::writeOnly);
            for (int y = 0; y < GH; ++y)
                for (int x = 0; x < GW; ++x)
                {
                    const auto c = buf[static_cast<size_t>(y * GW + x)];
                    reinterpret_cast<PixelRGB*>(bd.getPixelPointer(x, y))
                        ->setARGB(0xff, static_cast<uint8>(c >> 16), static_cast<uint8>(c >> 8), static_cast<uint8>(c));
                }
        }
        g.setImageResamplingQuality(Graphics::lowResamplingQuality);
        g.drawImage(image, 0, 0, GW * 2, GH * 2, 0, 0, GW, GH);
        static const auto inter = Typeface::createSystemTypefaceFor(BinaryData::InterMedium_ttf,
                                                                     BinaryData::InterMedium_ttfSize);
        static const auto mono = Typeface::createSystemTypefaceFor(BinaryData::JetBrainsMonoRegular_ttf,
                                                                    BinaryData::JetBrainsMonoRegular_ttfSize);
        for (const auto& l : labels)
        {
            g.setFont(Font(FontOptions(l.inter ? inter : mono).withHeight(l.size * 1.21f)));
            g.setColour(Colour(l.colour));
            const auto just = l.align == 1 ? Justification::horizontallyCentred
                            : l.align == 2 ? Justification::right : Justification::left;
            g.drawSingleLineText(l.text, roundToInt(l.x * 2), roundToInt(l.y * 2), just);
        }
    }

private:
    void px(int x, int y, uint32_t c)
    {
        if (x >= 0 && y >= 0 && x < GW && y < GH) buf[static_cast<size_t>(y * GW + x)] = c;
    }
    std::vector<uint32_t> buf = std::vector<uint32_t>(static_cast<size_t>(GW * GH), pal::desk);
    std::vector<Label> labels;
    Image image {Image::RGB, GW, GH, true};
};

class ParamGesture
{
public:
    explicit ParamGesture(Processor& owner) : p(owner) {}
    ~ParamGesture() { end(); }
    void begin(const char* id, unsigned midiMask = 0)
    {
        end();
        value = p.state.getParameter(id);
        mask = midiMask;
        if (value != nullptr) value->beginChangeGesture();
        releaseMidi();
    }
    void set(float normalized)
    {
        if (value == nullptr) return;
        value->setValueNotifyingHost(jlimit(0.0f, 1.0f, normalized));
        releaseMidi();
    }
    float get() const { return value != nullptr ? value->getValue() : 0.0f; }
    void end()
    {
        if (value != nullptr) value->endChangeGesture();
        value = nullptr;
    }
    bool active() const { return value != nullptr; }

private:
    void releaseMidi() const { if (mask != 0) p.releaseMidi.fetch_or(mask); }
    Processor& p;
    RangedAudioParameter* value = nullptr;
    unsigned mask = 0;
};

struct MachineInfo
{
    const char* name;
    const char* lane;
    const char* base;
    const char* depth;
    unsigned midi;
    uint32_t colour;
    const char* help;
};

const std::array<MachineInfo, 7> machines {{
    {"POSITION", "POS", "x", "dPos", 1, pal::ink, "POSITION: where the reader sits on the disc. the strip shows the read point"},
    {"RATE", "RATE", "y", "dRate", 2, pal::ink, "RATE: how fast the track runs under the reader. left of centre runs backwards"},
    {"PITCH", "PITCH", "rateShift", "dPitch", 16, pal::ink, "PITCH: grey wave = original, red wave = transposed. long ticks are octaves"},
    {"SPLICE", "SPLC", "seam", "dSplice", 0, pal::ink, "SPLICE: two slices overlap. the red cross is the fade between them"},
    {"FREEZE", "FRZ", "link", "dFreeze", 4, pal::cyan, "FREEZE: how strongly the patch acts. spectrum bends the reader, or the tail picks the next layer"},
    {"BLEND", "BLND", "blend", "dBlend", 0, pal::brown, "BLEND: reader against frozen spectrum. dithered = reader, red = spectrum"},
    {"SMEAR", "SMR", "smear", "dSmear", 8, pal::mag, "SMEAR: each cut leaves echoes that drift away and dissolve"},
}};

const std::array<MachineInfo, 6> reelKnobs {{
    {"GENE SIZE", "GENE", "rGene", "drGene", 0, pal::ink, "GENE SIZE: how long each played piece of the splice is. small = grains, full = the whole splice"},
    {"SLIDE", "SLID", "rSlide", "drSlide", 0, pal::ink, "SLIDE: where in the splice the genes start"},
    {"VARI-SPEED", "SPED", "rSpeed", "drSpeed", 0, pal::ink, "VARI-SPEED: tape speed and pitch together. left of centre plays backwards"},
    {"MORPH", "MRPH", "rMorph", "drMorph", 0, pal::mag, "MORPH: gaps between genes, then overlap, then a dense cloud with scattered pitch"},
    {"ORGANIZE", "ORG", "rOrg", "drOrg", 0, pal::cyan, "ORGANIZE: which splice of the reel is playing"},
    {"SOS", "SOS", "rSos", "drSos", 0, pal::red, "SOS: sound on sound. right = only the reel, left = the live input plays and records over it"},
}};
const std::array<MachineInfo, 3> stretchKnobs {{
    {"STRETCH", "STR", "sFactor", "dsFactor", 0, pal::ink, "STRETCH: how slowly the read head crawls through the tape. right = up to 64 times slower"},
    {"WINDOW", "WIN", "sWindow", "dsWindow", 0, pal::ink, "WINDOW: how long each smeared moment is. short = grainy, long = a still surface"},
    {"SPREAD", "SPRD", "sSpread", "dsSpread", 0, pal::cyan, "SPREAD: how different left and right are. right = wide and floating"},
}};
const std::array<MachineInfo, 3> overviewKnobs {{
    {"WARP", "WARP", nullptr, "morphX", 0, pal::red, "WARP morph: drag left or right. only moves the warp machine"},
    {"REEL", "REEL", nullptr, "mxReel", 0, pal::green, "REEL morph: drag left or right. only moves the reel"},
    {"STRETCH", "STRC", nullptr, "mxStretch", 0, pal::cyan, "STRETCH morph: drag left or right. only moves the stretch"},
}};

enum Id
{
    none = 0, follow0 = 1, alignB = 4, captureB, demoB, liveB, playB, freezeB, printB, printSrc, patchB,
    discArea, tag0, solo1 = tag0 + 4, tile0 = solo1 + 3, lane0 = tile0 + 7, laser = lane0 + 7, pad, keepB,
    mem0, stopB = mem0 + 3, readerObj, freezeObj, blendObj, smearObj, outObj,
    page0, recB = page0 + 4, spliceB, clearB, eraseB, holdB, reelIn0, stretchIn0 = reelIn0 + 6,
    level0 = stretchIn0 + 6, open0 = level0 + 3, reelObj = open0 + 3, inObj, pDisc0, del0 = pDisc0 + 3,
    presetPrev = del0 + 3, presetNext, presetName, stretchObj
};

struct Region
{
    int x, y, w, h, id;
    String help;
};
} // namespace warpUI

class Editor final : public AudioProcessorEditor, public FileDragAndDropTarget, private Timer
{
public:
    explicit Editor(Processor& owner) : AudioProcessorEditor(owner), p(owner), gesture(owner)
    {
        setSize(warpUI::GW * 2, warpUI::GH * 2);
        setWantsKeyboardFocus(false);
        p.monitorOpen.store(true);
        startTimerHz(30);
    }
    ~Editor() override
    {
        stopTimer();
        p.monitorOpen.store(false);
    }

    void paint(Graphics& g) override
    {
        regions.clear();
        cv.clear();
        drawDesk();
        drawTopBar();
        if (page == 0) drawOverview();
        else if (page == 2) drawReel();
        else if (page == 3) drawStretch();
        else { drawDeck(); drawMachines(); }
        drawMorph();
        drawStatus();
        cv.present(g);
    }

    void mouseMove(const MouseEvent& e) override
    {
        const auto* r = hit(e.position);
        hover = r != nullptr ? r->id : 0;
        const bool lane = hover >= warpUI::lane0 && hover < warpUI::lane0 + 7;
        const bool tile = (hover >= warpUI::tile0 && hover < warpUI::tile0 + 7) || (hover >= warpUI::level0 && hover < warpUI::level0 + 3);
        setMouseCursor(hover == warpUI::laser ? MouseCursor::LeftRightResizeCursor
                       : lane ? MouseCursor::UpDownResizeCursor
                       : hover == warpUI::pad ? MouseCursor::CrosshairCursor
                       : tile ? MouseCursor::UpDownLeftRightResizeCursor
                       : hover != 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    }
    void mouseExit(const MouseEvent&) override { hover = 0; }

    // ---------- dropped audio files ----------
    bool isInterestedInFileDrag(const StringArray& files) override
    {
        for (const auto& f : files)
            if (File(f).hasFileExtension("wav;wave;aif;aiff;flac;ogg;mp3;m4a;caf")) return true;
        return false;
    }
    void fileDragMove(const StringArray&, int x, int y) override
    {
        const auto* r = hit({static_cast<float>(x), static_cast<float>(y)});
        hover = r != nullptr ? r->id : 0;
        dropTarget = targetFor(hover);
    }
    void fileDragExit(const StringArray&) override { hover = 0; dropTarget = -1; }
    void filesDropped(const StringArray& files, int x, int y) override
    {
        fileDragMove(files, x, y);
        const auto target = dropTarget;
        hover = 0;
        dropTarget = -1;
        for (const auto& f : files)
            if (isInterestedInFileDrag(StringArray(f))) { loadFile(File(f), target); break; }
    }

    void mouseDown(const MouseEvent& e) override
    {
        using namespace warpUI;
        const auto* r = hit(e.position);
        if (r == nullptr) return;
        const int id = r->id;
        const auto q = grid(e.position);
        dragId = 0;
        const auto flags = p.flags.load();
        // the live input counts as a source too: freeze, print and the discs work before CAPTURE
        const bool captured = (flags & 1) != 0 || p.liveSource.load();
        const int prints = captured ? flags >> 3 : 0;
        if (id >= follow0 && id < follow0 + 3) setChoice("follow", id - follow0);
        else if (id == alignB && roundToInt(param("follow")) == 2) setChoice("align", param("align") > 0.5f ? 0 : 1);
        else if (id == captureB && (flags & 1) == 0) p.commands.fetch_or(capture);
        else if (id == demoB) p.commands.fetch_or(demo);
        else if (id == liveB) p.commands.fetch_or(live);
        else if (id == playB)
        {
            if (p.hasTransport.load()) p.hostHold.store(!p.hostHold.load());
            else p.localPlay.store(!p.localPlay.load());
        }
        else if (id == freezeB || id == freezeObj) { if (captured) p.commands.fetch_or(freeze); }
        else if (id == printB) { if (captured) p.commands.fetch_or(print); }
        else if (id == printSrc)
        {
            // MIX > SPEC > READ > TAIL > MIX
            const bool tail = param("printTail") > 0.5f;
            const int src = roundToInt(param("print"));
            if (tail) { setChoice("printTail", 0); setChoice("print", 0); }
            else if (src < 2) setChoice("print", static_cast<float>(src + 1));
            else setChoice("printTail", 1);
        }
        else if (id == patchB) setChoice("patch", param("patch") > 0.5f ? 0 : 1);
        else if (id >= tag0 && id < tag0 + 4) { if (captured && id - tag0 <= prints) p.freezeLayer.store(id - tag0); }
        else if (id >= solo1 && id < solo1 + 3)
        {
            const int row = id - solo1 + 1;
            p.soloLayer.store(p.soloLayer.load() == row ? 0 : row);
        }
        else if (id == keepB) { if ((flags & 2) == 0) p.commands.fetch_or(keep); }
        else if (id == stopB) { if ((flags & 2) != 0) p.commands.fetch_or(keep); }
        else if (id >= mem0 && id < mem0 + 3) setChoice("memory", static_cast<float>(id - mem0));
        else if (id >= page0 && id < page0 + 4) page = id - page0;
        else if (id >= open0 && id < open0 + 3) page = id - open0 + 1;
        else if (id == recB) p.commands.fetch_or(reelRec);
        else if (id == spliceB) p.commands.fetch_or(reelSplice);
        else if (id == clearB) p.commands.fetch_or(reelClear);
        else if (id == eraseB) p.commands.fetch_or(reelErase);
        else if (id == holdB) setChoice("sHold", param("sHold") > 0.5f ? 0 : 1);
        else if (id >= reelIn0 && id < reelIn0 + 6) setChoice("reelIn", static_cast<float>(id - reelIn0));
        else if (id >= stretchIn0 && id < stretchIn0 + 6) setChoice("stretchIn", static_cast<float>(id - stretchIn0));
        else if (id >= level0 && id < level0 + 3)
        {
            static const std::array<const char*, 3> lv {"lvWarp", "lvReel", "lvStretch"};
            gesture.begin(lv[static_cast<size_t>(id - level0)]);
            dragId = id; dragStart = q; dragValue = gesture.get();
        }
        else if (id >= tile0 && id < tile0 + 7)
        {
            const auto& m = knob(static_cast<size_t>(id - tile0));
            gesture.begin(m.base, m.midi);
            dragId = id; dragStart = q; dragValue = gesture.get();
        }
        else if (id >= lane0 && id < lane0 + 7)
        {
            gesture.begin(knob(static_cast<size_t>(id - lane0)).depth);
            dragId = id; dragStart = q; dragValue = gesture.get();
            if (page == 0) mouseDrag(e);
        }
        else if (id == laser || id == pad)
        {
            dragId = id;
            gesture.begin(morphParam(page));
            if (id == pad && page <= 1) yGesture.begin("morphY");
            mouseDrag(e);
        }
        else if (id >= del0 && id < del0 + 3) p.deleteRows.fetch_or(1u << (id - del0 + 1));
        else if (id == presetPrev || id == presetNext)
            loadPreset((presetIndex + (id == presetNext ? 1 : static_cast<int>(presets().size()) - 1)) % static_cast<int>(presets().size()));
        else if (id == presetName) presetMenu();
        else if (id == discArea && captured)
        {
            dragId = id;
            gesture.begin("x", 1);
            mouseDrag(e);
        }
        repaint();
    }

    void mouseDrag(const MouseEvent& e) override
    {
        using namespace warpUI;
        const auto q = grid(e.position);
        if (dragId >= level0 && dragId < level0 + 3)
            gesture.set(dragValue + (dragStart.y - q.y) / 40.0f);
        else if (dragId >= tile0 && dragId < tile0 + 7)
            gesture.set(dragValue + ((q.x - dragStart.x) - (q.y - dragStart.y)) / 2.0f / (84 * 1.2f));
        else if (dragId >= lane0 && dragId < lane0 + 7)
        {
            if (page == 0) gesture.set((q.x - laneX) / (laneW - 1.0f));
            else gesture.set(dragValue + (dragStart.y - q.y) / 80.0f);
        }
        else if (dragId == laser) gesture.set((q.x - laneX) / (laneW - 1.0f));
        else if (dragId == pad)
        {
            gesture.set((q.x - padX) / (padW - 1.0f));
            if (page <= 1) yGesture.set((padY + padH - 1 - q.y) / (padH - 1.0f));
        }
        else if (dragId == discArea)
        {
            if (roundToInt(param("follow")) > 0) gesture.set((q.x - 20) / 180.0f);
            else
            {
                const auto d = discs()[static_cast<size_t>(std::clamp(p.shownLayer.load(), 0, 3))];
                const auto dx = (q.x - 110) / static_cast<float>(d.rx), dy = (q.y - d.cy) / static_cast<float>(d.ry);
                if (std::abs(dx) + std::abs(dy) < 0.05f) return;
                const auto angle = std::atan2(dy, dx) / tau + 0.25f;
                const auto phase = angle - std::floor(angle);
                gesture.set(phase);
                p.manualPosition.store(phase);
            }
        }
        repaint();
    }

    void mouseUp(const MouseEvent&) override
    {
        gesture.end();
        yGesture.end();
        dragId = 0;
    }

    void mouseDoubleClick(const MouseEvent& e) override
    {
        using namespace warpUI;
        const auto* r = hit(e.position);
        if (r == nullptr) return;
        const char* id = nullptr;
        if (r->id >= tile0 && r->id < tile0 + 7) id = knob(static_cast<size_t>(r->id - tile0)).base;
        if (r->id >= lane0 && r->id < lane0 + 7) id = knob(static_cast<size_t>(r->id - lane0)).depth;
        if (id == nullptr) return;
        if (auto* param = p.state.getParameter(id))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost(param->getDefaultValue());
            param->endChangeGesture();
        }
    }

private:
    using Canvas = warpUI::Canvas;
    struct DiscPos { int cy, rx, ry; };
    static std::array<DiscPos, 4> discs() { return {{{72, 88, 17}, {120, 76, 12}, {146, 76, 12}, {172, 76, 12}}}; }
    static constexpr int laneX = 50, laneW = 372, padX = 432, padY = 319, padW = 96, padH = 68;

    // ---------- helpers ----------
    float param(const char* id) const { return p.state.getRawParameterValue(id)->load(); }
    float norm(const char* id) const
    {
        auto* prm = p.state.getParameter(id);
        return prm->convertTo0to1(param(id));
    }
    void setChoice(const char* id, float actual)
    {
        auto* prm = p.state.getParameter(id);
        prm->beginChangeGesture();
        prm->setValueNotifyingHost(prm->convertTo0to1(actual));
        prm->endChangeGesture();
    }
    // the knobs of the page on screen: warp machines, reel, stretch, or the machines themselves on the overview
    size_t knobCount() const { return page == 1 ? 7 : page == 2 ? 6 : 3; }
    const warpUI::MachineInfo& knob(size_t i) const
    {
        using namespace warpUI;
        if (page == 2) return reelKnobs[std::min<size_t>(i, 5)];
        if (page == 3) return stretchKnobs[std::min<size_t>(i, 2)];
        if (page == 0) return overviewKnobs[std::min<size_t>(i, 2)];
        return machines[std::min<size_t>(i, 6)];
    }
    float baseOf(size_t i) const { return knob(i).base != nullptr ? norm(knob(i).base) : 0.0f; }
    float depthOf(size_t i) const { return param(knob(i).depth); }
    // each machine has its own morph X; WARP's comes from the hand (and KEEP)
    float morphOf(int pg) const { return pg == 2 ? param("mxReel") : pg == 3 ? param("mxStretch") : p.shownMorphX.load(); }
    const char* morphParam(int pg) const { return pg == 2 ? "mxReel" : pg == 3 ? "mxStretch" : "morphX"; }
    float eff(size_t i) const
    {
        if (page == 0) return morphOf(static_cast<int>(i) + 1);
        return jlimit(0.0f, 1.0f, baseOf(i) + depthOf(i) * morphOf(page));
    }
    String fmt(size_t i) const
    {
        const auto v = eff(i);
        switch (i)
        {
            case 1: return String(p.readSpeed.load(), 2) + "x";
            case 2: { const auto st = roundToInt((v - 0.5f) * 48); return (st > 0 ? "+" : "") + String(st) + " ST"; }
            case 3: return String(roundToInt(v * 48)) + " MS";
            default: return String(roundToInt(v * 100)) + "%";
        }
    }
    static Point<float> grid(Point<float> screen) { return screen / 2.0f; }
    const warpUI::Region* hit(Point<float> screen) const
    {
        const auto q = grid(screen);
        for (auto it = regions.rbegin(); it != regions.rend(); ++it)
            if (q.x >= it->x && q.y >= it->y && q.x < it->x + it->w && q.y < it->y + it->h) return &*it;
        return nullptr;
    }
    void reg(int x, int y, int w, int h, int id, const String& help) { regions.push_back({x, y, w, h, id, help}); }
    bool hovered(int id) const { return hover == id; }

    // ---------- chrome ----------
    void button(int x, int y, int w, const String& label, int style, int id, const String& help)
    {
        using namespace warpUI;
        // style 0 grey, 1 on (red), 2 red action, 3 disabled
        const int h = 11;
        if (style != 3) cv.rect(x + 1, y + 1, w, h, pal::ink);
        cv.rect(x, y, w, h, style == 1 || style == 2 ? pal::red : style == 3 ? pal::well : pal::win);
        cv.frame(x, y, w, h, hovered(id) && style != 3 ? pal::red : pal::ink);
        if (hovered(id) && style == 0) cv.rect(x + 1, y + 1, w - 2, h - 2, 0xffd8d8d8);
        cv.text(label, x + w / 2.0f, y + 8.2f, 11, style == 1 || style == 2 ? pal::white : style == 3 ? pal::grey : pal::ink, false, 1);
        if (id != 0) reg(x, y, w, h, id, help);
    }
    void bandChip(int x, int y, int w, const String& label, bool on, int id, const String& help)
    {
        using namespace warpUI;
        cv.rect(x, y, w, 8, on ? pal::white : pal::red);
        cv.frame(x, y, w, 8, hovered(id) && !on ? pal::chip : pal::white);
        cv.text(label, x + w / 2.0f, y + 6.3f, 9, on ? pal::red : pal::white, false, 1);
        if (id != 0) reg(x, y, w, 8, id, help);
    }
    void windowBox(int x, int y, int w, int h, const String& title, const String& sub)
    {
        using namespace warpUI;
        cv.rect(x + 3, y + 3, w, h, pal::ink);
        cv.rect(x, y, w, h, pal::win);
        cv.frame(x, y, w, h, pal::ink);
        cv.rect(x + 1, y + 1, w - 2, 10, pal::red);
        cv.line(x + 1, y + 11, x + w - 2, y + 11, pal::ink);
        cv.rect(x + 4, y + 3, 5, 5, pal::white);
        cv.text(title, x + 12.0f, y + 8.6f, 12, pal::white, true);
        if (sub.isNotEmpty()) cv.text(sub, x + 16.0f + title.length() * 6.6f, y + 8.4f, 10, pal::white);
    }
    void measuring(int x, int y, int w, int h)
    {
        using namespace warpUI;
        cv.rect(x, y, w, h, pal::well);
        for (int j = y; j < y + h; j += 16) for (int i = x; i < x + w; i += 2) cv.p(i, j, pal::lg);
        for (int i = x; i < x + w; i += 16) for (int j = y; j < y + h; j += 2) cv.p(i, j, pal::lg);
        for (int j = y + 16; j < y + h - 4; j += 32)
            for (int i = x + 32; i < x + w - 4; i += 64)
            {
                cv.line(i - 3, j, i + 3, j, pal::red);
                cv.line(i, j - 3, i, j + 3, pal::red);
            }
        cv.frame(x, y, w, h, pal::ink);
    }
    void drawDesk()
    {
        using namespace warpUI;
        for (int y = 2; y < GH; y += 4)
            for (int x = 2; x < GW; x += 4) cv.p(x, y, pal::dot);
    }

    // ---------- objects ----------
    // kind 0 = pressed source, 1 = burned print, 2 = empty slot
    void disc(int cx, int cy, int rx, int ry, float rot, float seed, bool active, uint32_t type, int kind,
              float readPhase, float progress)
    {
        using namespace warpUI;
        const auto frx = static_cast<float>(rx), fry = static_cast<float>(ry);
        if (kind == 2)
        {
            for (int i = 0; i < 160; ++i)
            {
                const auto a = i / 160.0f * tau;
                if ((i / 3) % 2 == 0) cv.p(cx + std::cos(a) * frx, cy + std::sin(a) * fry, pal::grey);
            }
            cv.line(cx - 3, cy, cx + 3, cy, pal::grey);
            cv.line(cx, cy - 3, cx, cy + 3, pal::grey);
            return;
        }
        const int th = kind == 0 ? 5 : 3;
        for (int x = -rx; x <= rx; ++x)
        {
            const auto yb = cy + fry * std::sqrt(std::max(0.0f, 1 - (x / frx) * (x / frx)));
            for (int k = 1; k <= th; ++k)
            {
                const auto X = static_cast<float>(cx + x), Y = std::round(yb) + k;
                if (kind == 0) { if (k == th || (cx + x) % 7 == 0) cv.p(X, Y, pal::ink); else cv.sh(X, Y, 0.35f, pal::ink); }
                else
                {
                    cv.sh(X, Y, 0.55f, pal::ink);
                    if (k == 2 && ((cx + x + static_cast<int>(Y)) & 1)) cv.p(X, Y, type);
                    if (k == 3) cv.p(X, Y, pal::ink);
                }
            }
        }
        for (int y = -ry; y <= ry; ++y)
            for (int x = -rx; x <= rx; ++x)
            {
                const auto dx = x / frx, dy = y / fry, r = std::sqrt(dx * dx + dy * dy);
                if (r > 1) continue;
                const auto X = static_cast<float>(cx + x), Y = static_cast<float>(cy + y);
                const auto screenAngle = std::atan2(dy, dx) / tau + 0.25f;
                const auto phase = screenAngle - std::floor(screenAngle);
                if (r > 0.94f)
                {
                    const bool burning = progress > 0 && phase < progress;
                    cv.p(X, Y, active || burning ? pal::red : pal::ink);
                    continue;
                }
                if (kind == 0 && r > 0.9f) { cv.p(X, Y, pal::white); continue; }
                if (kind == 0 && r > 0.87f) { cv.p(X, Y, pal::ink); continue; }
                if (r < 0.2f)
                {
                    if (r < 0.09f) cv.p(X, Y, pal::well);
                    else if (r < 0.115f) cv.p(X, Y, pal::ink);
                    else { cv.p(X, Y, pal::hub); cv.sh(X, Y, 0.12f, pal::grey); }
                    continue;
                }
                const auto a = std::atan2(dy, dx) + rot;
                float lv;
                if (kind == 0) lv = (std::sin(r * 70) > 0.55f ? 0.75f : 0.06f) + (r > 0.48f && r < 0.52f ? 0.9f : 0.0f);
                else lv = 0.22f + 0.18f * std::sin(a * 3 + seed) + 0.16f * std::sin(r * 34 + seed * 2)
                          + 0.12f * std::sin(a * 7 - r * 9 + seed);
                cv.p(X, Y, kind == 0 ? pal::white : pal::face);
                if (active && r > 0.3f)
                {
                    auto d = std::abs(phase - readPhase);
                    d = std::min(d, 1 - d);
                    if (d < 0.025f) lv = 2;
                }
                if (lv >= 2) cv.p(X, Y, pal::red);
                else cv.sh(X, Y, lv, pal::ink);
            }
    }

    void station(int x, int y, int w, int h, const String& name)
    {
        using namespace warpUI;
        cv.rect(x + 2, y + 2, w, h, pal::ink);
        cv.rect(x, y, w, h, pal::white);
        cv.frame(x, y, w, h, pal::ink);
        cv.rect(x, y, w, 9, pal::ink);
        cv.text(name, x + 4.0f, y + 6.8f, 9, pal::white);
    }

    void hann(int x, int y, int w, int h, float lv, uint32_t outline)
    {
        for (int k = 0; k < w; ++k)
        {
            const auto s = std::sin(MathConstants<float>::pi * k / static_cast<float>(w));
            const auto e = s * s * h;
            for (int j = 0; j < static_cast<int>(e); ++j) cv.sh(x + k, y - j, lv, warpUI::pal::ink);
            cv.p(x + k, y - e, outline);
        }
    }

    // small artwork inside a tile, v = effective value 0..1
    void art(size_t i, int x, int y, int w, int h, float v)
    {
        using namespace warpUI;
        const int mid = y + h / 2;
        switch (i)
        {
            case 0:
            {
                for (int j = 0; j < 4; ++j)
                    for (int k = x; k < x + w; ++k)
                    {
                        cv.sh(k, y + 6 + j * 5, 0.35f + 0.25f * std::sin(k * 0.4f + j * 2), pal::ink);
                        cv.sh(k, y + 7 + j * 5, 0.2f, pal::ink);
                    }
                const int lx = x + 2 + static_cast<int>(v * (w - 4));
                cv.line(lx, y, lx, y + h - 1, pal::red);
                cv.rect(lx - 2, y, 5, 3, pal::red);
                for (int j = 0; j < 4; ++j) cv.rect(lx - 1, y + 6 + j * 5, 3, 2, pal::red);
                break;
            }
            case 1:
            {
                const int cx = x + w / 2, cy = mid, r = std::min(h / 2 - 2, 16);
                const auto sp = p.readSpeed.load();
                for (int yy = -r; yy <= r; ++yy)
                    for (int xx = -r; xx <= r; ++xx)
                    {
                        const auto d = std::hypot(static_cast<float>(xx), static_cast<float>(yy)) / r;
                        if (d > 1) continue;
                        if (d > 0.9f) cv.p(cx + xx, cy + yy, pal::ink);
                        else if (d < 0.25f) cv.p(cx + xx, cy + yy, d < 0.12f ? pal::white : pal::ink);
                        else cv.sh(cx + xx, cy + yy, 0.2f + 0.2f * std::sin((std::atan2(static_cast<float>(yy), static_cast<float>(xx)) + spin) * 4), pal::ink);
                    }
                const auto span = std::min(std::abs(sp) / 2, 1.0f) * MathConstants<float>::pi * 1.6f;
                const auto R = static_cast<float>(r + 4);
                const float dir = sp < 0 ? -1.0f : 1.0f;
                if (std::abs(sp) > 0.04f)
                {
                    float lastX = 0, lastY = 0;
                    for (int k = 0; k <= 40; ++k)
                    {
                        const auto a = -MathConstants<float>::halfPi + dir * span * k / 40.0f;
                        lastX = cx + std::cos(a) * R; lastY = cy + std::sin(a) * R * 0.95f;
                        cv.p(lastX, lastY, pal::red); cv.p(lastX + 1, lastY, pal::red);
                    }
                    const auto a = -MathConstants<float>::halfPi + dir * span;
                    const auto tx = -std::sin(a) * dir, ty = std::cos(a) * dir;
                    for (int k = 0; k < 5; ++k)
                    {
                        cv.p(lastX - tx * k + ty * k * 0.7f, lastY - ty * k - tx * k * 0.7f, pal::red);
                        cv.p(lastX - tx * k - ty * k * 0.7f, lastY - ty * k + tx * k * 0.7f, pal::red);
                    }
                }
                else { cv.line(cx - r - 6, cy, cx - r - 2, cy, pal::red); cv.line(cx + r + 2, cy, cx + r + 6, cy, pal::red); }
                break;
            }
            case 2:
            {
                const auto st = (v - 0.5f) * 48, f = std::pow(2.0f, st / 12), A = (h - 12) / 2.0f - 1, cy = y + A + 2;
                float g0 = 0, r0 = 0;
                for (int k = 0; k < w; ++k)
                {
                    const auto ph = k / static_cast<float>(w) * tau * 2;
                    const auto g1 = cy - std::sin(ph) * A, r1 = cy - std::sin(ph * f + spin * 3) * A * 0.85f;
                    if (k > 0) { cv.line(x + k - 1, g0, x + k, g1, pal::grey, 2); cv.line(x + k - 1, r0, x + k, r1, pal::red); }
                    g0 = g1; r0 = r1;
                }
                const int ly = y + h - 6;
                cv.line(x, ly, x + w - 1, ly, pal::ink);
                for (int s = -24; s <= 24; ++s)
                {
                    const int X = x + (s + 24) * (w - 1) / 48;
                    cv.line(X, ly, X, ly + (s % 12 == 0 ? 5 : 2), pal::ink);
                }
                cv.rect(x + static_cast<int>((st + 24) / 48 * (w - 1)) - 1, ly - 3, 3, 9, pal::red);
                break;
            }
            case 3:
            {
                const auto ov = 4 + v * (w * 0.45f);
                const auto a2 = x + w / 2.0f + ov / 2, b1 = x + w / 2.0f - ov / 2;
                for (int k = x + 2; k < static_cast<int>(a2); ++k)
                {
                    const auto e = k > b1 ? 1 - (k - b1) / ov : 1.0f;
                    const auto hh = (h / 2.0f - 3) * e * (0.6f + 0.4f * std::abs(std::sin(k * 0.5f)));
                    cv.line(k, mid - 6 - hh * 0.4f, k, mid - 6 + hh * 0.4f, pal::ink);
                }
                for (int k = static_cast<int>(b1); k < x + w - 2; ++k)
                {
                    const auto e = k < a2 ? (k - b1) / ov : 1.0f;
                    const auto hh = (h / 2.0f - 3) * e * (0.6f + 0.4f * std::abs(std::cos(k * 0.6f)));
                    for (int j = static_cast<int>(-hh * 0.4f); j < static_cast<int>(hh * 0.4f); ++j) cv.sh(k, mid + 6 + j, 0.5f, pal::ink);
                }
                cv.line(b1, mid - 12, a2, mid + 12, pal::red);
                cv.line(b1, mid + 12, a2, mid - 12, pal::red);
                cv.line(b1, y, b1, y + h - 1, pal::grey, 1);
                cv.line(a2, y, a2, y + h - 1, pal::grey, 1);
                break;
            }
            case 4:
            {
                const int n = w / 4;
                for (int k = 0; k < n; ++k)
                {
                    const bool held = k / static_cast<float>(n) < v;
                    const auto bin = p.spectrumBins[static_cast<size_t>(k * 24 / n)].load(std::memory_order_relaxed);
                    const auto shape = 0.25f + 0.6f * std::abs(std::sin(k * 1.7f) * std::cos(k * 0.3f));
                    const auto hh = static_cast<int>((h - 4) * (p.frozenSpectrum.load() ? jlimit(0.1f, 1.0f, bin) : shape)
                                                    * (held ? 1.0f : 0.6f));
                    if (held) cv.rect(x + k * 4, y + h - hh, 3, hh, pal::red);
                    else cv.srect(x + k * 4, y + h - hh, 3, hh, 0.45f, pal::ink);
                }
                break;
            }
            case 5:
            {
                const int sx = x + static_cast<int>(w * (1 - v));
                cv.srect(x + 2, y + 4, sx - x - 3, h - 8, 0.4f, pal::ink);
                cv.frame(x + 2, y + 4, std::max(2, sx - x - 3), h - 8, pal::ink);
                cv.rect(sx + 1, y + 4, x + w - sx - 3, h - 8, pal::red);
                cv.line(sx, y, sx, y + h - 1, pal::ink);
                break;
            }
            default:
            {
                for (int k = 0; k < 10; ++k)
                {
                    const int X = x + 3 + k * (w - 6) / 10;
                    const auto hh = static_cast<int>((h - 4) * std::exp(-k / (1 + v * 8)));
                    if (k == 0) cv.rect(X, y + h - hh, 3, hh, pal::red);
                    else if (k < 3) cv.rect(X, y + h - hh, 2, hh, pal::ink);
                    else cv.srect(X - 1, y + h - hh, 4, hh, 0.5f * v + 0.15f, pal::ink);
                }
            }
        }
    }

    void tile(size_t i, int x, int y, int w, int h)
    {
        using namespace warpUI;
        const int id = tile0 + static_cast<int>(i);
        cv.rect(x, y, w, h, pal::white);
        cv.frame(x, y, w, h, hovered(id) || dragId == id ? pal::red : pal::ink);
        const auto v = eff(i);
        cv.text(knob(i).name, x + 3.0f, y + 7.5f, 9, pal::ink);
        cv.text(page == 1 ? fmt(i) : pageFmt(i), x + w - 3.0f, y + 7.5f, 10, v > 0.75f ? pal::red : pal::ink, false, 2);
        if (page == 1) art(i, x + 4, y + 11, w - 8, h - 22, v);
        else if (page == 2) reelArt(i, x + 4, y + 11, w - 8, h - 22, v);
        else stretchArt(i, x + 4, y + 11, w - 8, h - 22, v);
        const int my = y + h - 7, mx = x + 4, mw = w - 8;
        cv.line(mx, my, mx + mw, my, pal::lg);
        cv.line(mx, my + 1, mx + mw, my + 1, pal::lg);
        const int bx = mx + static_cast<int>(baseOf(i) * mw);
        const int ex = mx + static_cast<int>(jlimit(0.0f, 1.0f, baseOf(i) + depthOf(i)) * mw);
        for (int k = std::min(bx, ex); k <= std::max(bx, ex); ++k)
        {
            cv.p(k, my + 3, pal::red);
            if (k % 2 == 0) cv.p(k, my + 4, pal::red);
        }
        const int vx = mx + static_cast<int>(v * mw);
        cv.rect(mx, my, std::max(0, vx - mx), 2, pal::ink);
        cv.rect(vx - 1, my - 2, 3, 6, pal::red);
        cv.rect(bx, my - 2, 1, 6, pal::ink);
        reg(x, y, w, h, id, String(knob(i).help) + ". drag to set where it starts, double click resets");
    }

    // ---------- 0.6 pages ----------
    float warpEff(size_t i) const
    {
        const auto& m = warpUI::machines[i];
        return jlimit(0.0f, 1.0f, norm(m.base) + param(m.depth) * p.shownMorphX.load());
    }
    String pageFmt(size_t i) const
    {
        const auto v = eff(i);
        if (page == 2)
        {
            if (i == 2) { const auto r = (v - 0.5f) * 4; return (r < 0 ? "-" : "") + String(std::abs(r), 2) + "x"; }
            if (i == 4) return "SPL " + String(p.reel.splice(v) + 1).paddedLeft('0', 2);
            return String(roundToInt(v * 100)) + "%";
        }
        if (i == 0) return String(std::pow(2.0f, v * 6.0f), 1) + "x";
        if (i == 1) return String(roundToInt(p.stretch.seconds(v) * 1000)) + " MS";
        return String(roundToInt(v * 100)) + "%";
    }

    void cable(float x0, float y0, float x1, float y1, uint32_t c, int dash = 0, bool thick = false)
    {
        const auto sag = std::abs(x1 - x0) * 0.1f + 6;
        float px = x0, py = y0;
        for (int k = 1; k <= 24; ++k)
        {
            const auto t = k / 24.0f, u = 1 - t;
            const auto cx0 = x0 + (x1 - x0) * 0.45f, cx1 = x1 - (x1 - x0) * 0.45f;
            const auto x = u * u * u * x0 + 3 * u * u * t * cx0 + 3 * u * t * t * cx1 + t * t * t * x1;
            const auto y = u * u * u * y0 + 3 * u * u * t * (y0 + sag) + 3 * u * t * t * (y1 + sag) + t * t * t * y1;
            cv.line(px, py, x, y, c, dash);
            if (thick) cv.line(px, py + 1, x, y + 1, c, dash);
            px = x; py = y;
        }
    }
    void jack(int x, int y, bool on)
    {
        using namespace warpUI;
        cv.rect(x - 2, y - 2, 5, 5, pal::ink);
        cv.p(x, y, on ? pal::red : pal::grey);
    }
    void screw(int x, int y)
    {
        using namespace warpUI;
        cv.circ(x, y, 2, pal::ink, false);
        cv.p(x - 1, y, pal::ink); cv.p(x + 1, y, pal::ink); cv.p(x, y, pal::ink);
    }
    void module(int x, int y, int w, int h, const String& name, int openId, int levelId, const char* level, const String& help)
    {
        using namespace warpUI;
        cv.rect(x + 3, y + 3, w, h, pal::ink);
        cv.rect(x, y, w, h, pal::win);
        for (int j = y + 1; j < y + h - 1; j += 3) for (int i = x + 1; i < x + w - 1; ++i) cv.sh(i, j, 0.12f, pal::ink);
        cv.frame(x, y, w, h, hovered(openId) ? pal::red : pal::ink);
        screw(x + 5, y + 5); screw(x + w - 6, y + 5); screw(x + 5, y + h - 6); screw(x + w - 6, y + h - 6);
        cv.rect(x + 11, y + 2, w - 22, 9, pal::red);
        cv.frame(x + 11, y + 2, w - 22, 9, pal::ink);
        cv.text(name, x + 14.0f, y + 8.6f, 11, pal::white, true);
        cv.text(String::fromUTF8("OPEN ▸"), x + w - 14.0f, y + 8.4f, 8, pal::white, false, 2);
        reg(x, y, w, 12, openId, help + ". click the title to open it");
        // level fader on the right edge
        const int fx = x + w - 10, fy = y + 16, fh = h - 26;
        const auto v = param(level);
        cv.rect(fx, fy, 4, fh, pal::ink);
        const int ky = fy + fh - 1 - static_cast<int>(v * (fh - 1));
        cv.rect(fx - 2, ky - 1, 8, 3, v > 0.001f ? pal::red : pal::white);
        cv.frame(fx - 2, ky - 1, 8, 3, pal::ink);
        reg(fx - 3, fy - 2, 10, fh + 4, levelId, name + " level into OUT: drag up or down. at the bottom it is silent but can still feed others");
    }
    void inputChips(int x, int y, int w, int first, const char* paramId, const std::array<const char*, 6>& names, int prints, const String& who)
    {
        using namespace warpUI;
        const int sel = roundToInt(param(paramId));
        const int cw = w / 6;
        for (int k = 0; k < 6; ++k)
        {
            const bool off = k >= 2 && k <= 4 && k - 1 > prints;
            const bool on = sel == k;
            cv.rect(x + k * cw, y, cw - 1, 8, on ? pal::red : off ? pal::well : pal::white);
            cv.frame(x + k * cw, y, cw - 1, 8, hovered(first + k) ? pal::red : pal::ink);
            cv.text(names[static_cast<size_t>(k)], x + k * cw + (cw - 1) / 2.0f, y + 6.2f, 7, on ? pal::white : off ? pal::grey : pal::ink, false, 1);
            reg(x + k * cw, y, cw - 1, 8, first + k, who + " input: " + names[static_cast<size_t>(k)]
                + (k >= 2 && k <= 4 ? " (a warp print used as its own sound)" : ""));
        }
    }
    void reelWheel(int cx, int cy, int r, float pack, float rot)
    {
        using namespace warpUI;
        for (int y = -r; y <= r; ++y)
            for (int x = -r; x <= r; ++x)
            {
                const auto d = std::hypot(static_cast<float>(x), static_cast<float>(y));
                if (d > r) continue;
                const auto a = std::atan2(static_cast<float>(y), static_cast<float>(x)) + rot;
                if (d > r - 1.5f) cv.p(cx + x, cy + y, pal::ink);
                else if (d < r * 0.2f) cv.p(cx + x, cy + y, d < r * 0.08f ? pal::well : pal::ink);
                else if (d < r * (0.25f + pack * 0.7f)) { cv.p(cx + x, cy + y, pal::dg); cv.sh(cx + x, cy + y, 0.5f + 0.2f * std::sin(d * 2), pal::ink); }
                else
                {
                    cv.p(cx + x, cy + y, pal::win);
                    const bool hole = std::cos(3 * a) > 0.55f && d > r * 0.3f && d < r * 0.85f;
                    if (hole) cv.p(cx + x, cy + y, pal::white); else cv.sh(cx + x, cy + y, 0.15f, pal::ink);
                }
            }
    }
    void speaker(int x, int y, int w, int h)
    {
        using namespace warpUI;
        cv.rect(x + 3, y + 3, w, h, pal::ink);
        cv.rect(x, y, w, h, pal::dg);
        cv.frame(x, y, w, h, hovered(outObj) ? pal::red : pal::ink);
        cv.rect(x + 4, y + 4, w - 8, 9, pal::ink);
        cv.text("OUT", x + 7.0f, y + 10.6f, 9, pal::white);
        const auto lvl = std::min(1.0f, outLevel * 3);
        const int cx = x + w / 2;
        auto cone = [&](int cy, int r)
        {
            for (int yy = -r; yy <= r; ++yy)
                for (int xx = -r; xx <= r; ++xx)
                {
                    const auto d = std::hypot(static_cast<float>(xx), static_cast<float>(yy)) / r;
                    if (d > 1) continue;
                    cv.p(cx + xx, cy + yy, pal::lg);
                    cv.sh(cx + xx, cy + yy, d > 0.92f ? 1.0f : d < 0.22f ? 0.9f : 0.35f + 0.25f * std::sin(d * 18 - spin * 8 * lvl), pal::ink);
                }
        };
        cone(y + 22 + (h - 40) / 3, std::min(w / 2 - 6, 30));
        cone(y + h - 26, 12);
        reg(x, y, w, h, outObj, "OUT: everything lands here. each module's fader sets how much");
    }

    // ---------- signal flow ----------
    float level(Node n) const { return shown[static_cast<size_t>(n)]; }
    // a wire is an orthogonal path. lit = its sound reaches OUT, dots run in the direction of the signal
    void wire(std::initializer_list<Point<float>> pts, bool lit, float lvl, bool arrow = true)
    {
        using namespace warpUI;
        const std::vector<Point<float>> v(pts);
        const bool flowing = lit && lvl > 0.0005f;
        const auto c = lit ? pal::ink : pal::grey;
        float run = 0;
        for (size_t k = 1; k < v.size(); ++k)
        {
            const auto a = v[k - 1], b = v[k];
            cv.line(a.x, a.y, b.x, b.y, c, lit ? 0 : 2);
            if (lit) cv.line(a.x + (a.y != b.y ? 1 : 0), a.y + (a.x != b.x ? 1 : 0), b.x + (a.y != b.y ? 1 : 0), b.y + (a.x != b.x ? 1 : 0), c);
            const auto len = a.getDistanceFrom(b);
            if (flowing)
            {
                // spacing shrinks as the level rises: dense dots = loud
                const auto gap = jlimit(5.0f, 16.0f, 16.0f + 3.0f * Decibels::gainToDecibels(lvl, -60.0f) / 12.0f);
                for (auto d = std::fmod(flow - run, gap); d < len; d += gap)
                {
                    if (d < 0) continue;
                    const auto q = a + (b - a) * (d / len);
                    cv.rect(static_cast<int>(q.x) - 1, static_cast<int>(q.y) - 1, 3, 3, pal::red);
                }
            }
            run += len;
        }
        if (arrow && v.size() > 1)
        {
            const auto a = v[v.size() - 2], b = v.back();
            const int dx = b.x > a.x ? 1 : b.x < a.x ? -1 : 0, dy = b.y > a.y ? 1 : b.y < a.y ? -1 : 0;
            for (int k = 1; k <= 3; ++k)
                for (int j = -k; j <= k; ++j)
                    cv.p(b.x - dx * (k + 2) + dy * j, b.y - dy * (k + 2) + dx * j, lit ? pal::red : pal::grey);
        }
    }
    // six LEDs: -48, -36, -24, -12, -6, -1 dB
    void meter(int x, int y, float lvl)
    {
        using namespace warpUI;
        static constexpr std::array<float, 6> steps {-48, -36, -24, -12, -6, -1};
        const auto db = Decibels::gainToDecibels(lvl, -100.0f);
        for (size_t k = 0; k < steps.size(); ++k)
        {
            const bool on = db > steps[k];
            cv.rect(x + static_cast<int>(k) * 4, y, 3, 5, on ? (k >= 4 ? pal::red : pal::white) : pal::dg);
        }
    }
    static String srcName(int s, bool forReel)
    {
        static const std::array<const char*, 5> n {"IN", "WARP", "P1", "P2", "P3"};
        return s < 5 ? String(n[static_cast<size_t>(s)]) : String(forReel ? "STRETCH" : "REEL");
    }
    struct Flow { bool warp, reel, stretch; };
    // which machines are heard: directly through their fader, or through a machine that is heard
    Flow reach() const
    {
        const int ri = roundToInt(param("reelIn")), si = roundToInt(param("stretchIn"));
        const bool lw = param("lvWarp") > 0.001f, lr = param("lvReel") > 0.001f, ls = param("lvStretch") > 0.001f;
        const bool reel = lr || (si == 5 && ls), stretch = ls || (ri == 5 && lr);
        return {lw || (ri == 1 && reel) || (si == 1 && stretch), reel, stretch};
    }
    String pathText() const
    {
        const int ri = roundToInt(param("reelIn")), si = roundToInt(param("stretchIn"));
        const auto f = reach();
        const auto arrow = String::fromUTF8(" \xe2\x96\xb8 ");
        const auto pct = [](const char* id, float v) { ignoreUnused(id); return String(roundToInt(v * 100)) + "%"; };
        StringArray parts;
        const auto flags = p.flags.load();
        const int prints = (flags & 1) != 0 || p.liveSource.load() ? flags >> 3 : 0;
        const auto add = [&](const String& from, const String& name, const char* lv, bool heard)
        {
            const auto l = param(lv);
            if (!heard) return;
            const bool empty = from.startsWith("P") && from.getTrailingIntValue() > prints;
            parts.add(from + (empty ? " (empty)" : "") + arrow + name + (l > 0.001f ? arrow + "OUT " + pct(lv, l) : String(" (feeds only)")));
        };
        add("IN", "WARP", "lvWarp", f.warp);
        add(srcName(ri, true), p.reel.recorded() == 0 && !p.reel.isRecording() ? "REEL (empty)" : "REEL", "lvReel", f.reel);
        add(srcName(si, false), "STRETCH", "lvStretch", f.stretch);
        return parts.isEmpty() ? String("nothing reaches OUT: raise a fader") : parts.joinIntoString("  \xc2\xb7  ");
    }

    void drawOverview()
    {
        using namespace warpUI;
        const auto flags = p.flags.load();
        const bool captured = (flags & 1) != 0 || p.liveSource.load();
        const bool held = (flags & 1) != 0;
        const int prints = captured ? flags >> 3 : 0;
        const int ri = roundToInt(param("reelIn")), si = roundToInt(param("stretchIn"));
        const auto f = reach();
        const auto lw = param("lvWarp"), lr = param("lvReel"), ls = param("lvStretch");
        windowBox(6, 26, 624, 272, "OVERVIEW", "");
        cv.text("SIGNAL  " + pathText(), 80, 34.6f, 10, pal::white);
        measuring(10, 40, 616, 254);
        const auto head = [&](const char* t, int x) { cv.text(t, x, 50, 8, pal::dg); };
        head("1 SOUNDS", 18);
        head("2 MACHINES", 132);
        head("3 SUM", 506);
        head("4 OUT", 556);
        // geometry
        const int wx = 132, wy = 58, ww = 172, wh = 112;
        const int rx = 350, ry = 58, rw = 146, rh = 104;
        const int sx = 350, sy = 176, sw = 146, sh = 104;
        const std::array<int, 3> pcy {192, 226, 260};
        static const std::array<uint32_t, 3> types {pal::green, pal::cyan, pal::mag};
        // sounds
        disc(56, 76, 38, 10, spin, 0, true, pal::ink, captured ? 0 : 2, 0.0f, 0);
        cv.rect(20, 92, 72, 9, pal::ink);
        cv.text("IN · HOST", 56, 98.6f, 8, pal::white, false, 1);
        meter(44, 104, level(Node::in));
        reg(18, 62, 80, 48, inObj, "IN: the host input. drop an audio file here to make it the held source");
        for (int k = 1; k <= 3; ++k)
        {
            const int cy = pcy[static_cast<size_t>(k - 1)];
            const bool there = k <= prints;
            disc(56, cy, 30, 7, spin * 0.5f, static_cast<float>(k), false, types[static_cast<size_t>(k - 1)], there ? 1 : 2, 0.0f, 0);
            cv.rect(26, cy + 11, 60, 9, there ? pal::white : pal::well);
            cv.frame(26, cy + 11, 60, 9, pal::ink);
            cv.text("P" + String(k) + (there ? " · PRINTED" : " · EMPTY"), 52, cy + 17.6f, 8, there ? pal::ink : pal::grey, false, 1);
            reg(24, cy - 9, 64, 30, pDisc0 + k - 1, "P" + String(k) + ": a print from WARP. drop an audio file here to use it as P" + String(k));
            if (there)
            {
                const int bx = 77, by = cy + 12;
                cv.rect(bx, by, 8, 7, hovered(del0 + k - 1) ? pal::red : pal::ink);
                cv.line(bx + 2, by + 1, bx + 5, by + 5, pal::white);
                cv.line(bx + 5, by + 1, bx + 2, by + 5, pal::white);
                reg(bx, by, 8, 7, del0 + k - 1, "delete P" + String(k) + ". the newer prints move up");
            }
        }
        // WARP module
        module(wx, wy, ww, wh, "WARP", open0, level0, "lvWarp",
               String("WARP hears IN") + (held ? " (source held)" : " (live)") + ". prints go to P1-P3");
        meter(wx + ww - 74, wy + 4, level(Node::warp));
        cv.rect(wx + 6, wy + 15, ww - 22, wh - 21, pal::white);
        cv.frame(wx + 6, wy + 15, ww - 22, wh - 21, pal::ink);
        disc(wx + 40, wy + 34, 30, 7, spin, 0, true, pal::ink, captured ? 0 : 2, p.readPosition.load(), 0);
        for (int k = 1; k <= 3; ++k)
            disc(wx + 40, wy + 48 + k * 12, 26, 5, spin * 0.5f, static_cast<float>(k), p.shownLayer.load() == k,
                 types[static_cast<size_t>(k - 1)], k <= prints ? 1 : 2, p.readPosition.load(), 0);
        cv.rect(wx + 8, wy + 17, 28, 8, held ? pal::red : pal::ink);
        cv.text(held ? "HELD" : "LIVE", wx + 22.0f, wy + 23.2f, 7, pal::white, false, 1);
        for (size_t i = 0; i < 7; ++i)
        {
            const int yy = wy + 20 + static_cast<int>(i) * 12;
            cv.text(machines[i].lane, wx + 76.0f, yy + 5.0f, 7, pal::ink);
            const auto v = warpEff(i);
            for (int xx = 0; xx < 40; ++xx) cv.sh(wx + 102 + xx, yy + 1, xx / 40.0f < v ? 0.8f : 0.15f, pal::ink);
            cv.rect(wx + 102 + static_cast<int>(v * 39), yy, 2, 6, pal::red);
        }
        // REEL module
        module(rx, ry, rw, rh, "REEL", open0 + 1, level0 + 1, "lvReel", "REEL hears " + srcName(ri, true) + ". it cuts the sound into splices and replays them as genes");
        meter(rx + rw - 74, ry + 4, level(Node::reel));
        cv.rect(rx + 6, ry + 15, rw - 22, rh - 33, pal::white);
        cv.frame(rx + 6, ry + 15, rw - 22, rh - 33, pal::ink);
        {
            const auto& reel = p.reel;
            const int ix = rx + 6, iy = ry + 15, iw = rw - 22;
            reelWheel(ix + 14, iy + 16, 12, 0.6f, -spin * 2);
            reelWheel(ix + iw - 14, iy + 16, 12, 0.4f, -spin * 2);
            cv.rect(ix + 27, iy + 10, iw - 54, 12, pal::ink);
            const int n = reel.splicesUsed(), len = std::max(1, reel.recorded());
            for (int k = 1; k < n; ++k) cv.rect(ix + 27 + (iw - 54) * reel.spliceStart(k) / len, iy + 11, 2, 10, pal::red);
            if (reel.recorded() > 0) cv.rect(ix + 27 + static_cast<int>(reel.head() * (iw - 55)), iy + 8, 1, 16, pal::white);
            const int cur = reel.splice(p.shownReel.organize);
            const int shown = std::min(n, 8);
            for (int k = 0; k < shown; ++k)
            {
                const int X = ix + 4 + k * ((iw - 8) / 8);
                const int bw = (iw - 8) / 8 - 2;
                if (k == cur) cv.rect(X, iy + 30, bw, rh - 66, pal::red);
                else { cv.frame(X, iy + 30, bw, rh - 66, pal::ink); hann(X + 1, iy + 30 + rh - 68, bw - 2, static_cast<int>((rh - 70) * (0.3f + 0.6f * reel.peak(reel.spliceStart(k) / static_cast<float>(len), reel.spliceEnd(k) / static_cast<float>(len)))), 0.4f, pal::ink); }
            }
            if (reel.recorded() == 0) cv.text(reel.isRecording() ? "RECORDING" : "EMPTY REEL: OPEN > REC", ix + iw / 2.0f, iy + 44, 8, pal::grey, false, 1);
            if (reel.isRecording()) cv.rect(ix + iw - 7, iy + 2, 4, 4, pal::red);
        }
        static const std::array<const char*, 6> reelSources {"IN", "WARP", "P1", "P2", "P3", "STR"};
        static const std::array<const char*, 6> stretchSources {"IN", "WARP", "P1", "P2", "P3", "REEL"};
        reg(rx + 6, ry + 15, rw - 22, rh - 33, reelObj, "REEL: drop an audio file here to load it as the reel. it is cut at its transients");
        inputChips(rx + 6, ry + rh - 16, rw - 22, reelIn0, "reelIn", reelSources, prints, "REEL");
        // STRETCH module
        module(sx, sy, sw, sh, "STRETCH", open0 + 2, level0 + 2, "lvStretch", "STRETCH hears " + srcName(si, false) + ". it slows the sound into a still, liquid surface");
        meter(sx + sw - 74, sy + 4, level(Node::stretch));
        {
            const int ix = sx + 6, iy = sy + 15, iw = sw - 22, ih = sh - 33;
            cv.rect(ix, iy, iw, ih, pal::white);
            liquid(ix + 1, iy + 1, iw - 2, ih - 2, p.shownStretch.factor, p.stretch.shownLevel());
            cv.frame(ix, iy, iw, ih, pal::ink);
            if (p.shownStretch.hold) { cv.rect(ix + iw - 22, iy + 2, 20, 8, pal::red); cv.text("HOLD", ix + iw - 12.0f, iy + 8.2f, 7, pal::white, false, 1); }
        }
        inputChips(sx + 6, sy + sh - 16, sw - 22, stretchIn0, "stretchIn", stretchSources, prints, "STRETCH");
        // OUT
        speaker(536, 66, 80, 190);
        meter(564, 262, level(Node::out));

        // ---- wires: grey dashed = nobody hears it, black = heard, red dots = sound moving ----
        using P = Point<float>;
        const auto fp = [](int x, int y) { return P(static_cast<float>(x), static_cast<float>(y)); };
        // print path: WARP writes P1-P3
        {
            const bool printing = (flags & 4) != 0;
            const auto c = printing ? pal::red : pal::dg;
            cv.line(wx + 40, wy + wh + 1, wx + 40, 178, c, 2);
            cv.line(16, 178, wx + 40, 178, c, 2);
            cv.line(16, 178, 16, pcy[2], c, 2);
            for (const auto cy : pcy) { cv.line(16, cy, 24, cy, c, 2); cv.p(23, cy - 1, c); cv.p(23, cy + 1, c); }
            cv.text(printing ? "PRINTING" : "PRINT", wx + 44.0f, 183, 7, c);
        }
        // IN -> WARP: always
        wire({fp(94, 76), fp(114, 76), fp(114, 88), fp(wx - 1, 88)}, f.warp, level(Node::in));
        // machine inputs, each on its own riser
        const auto feed = [&](int src, bool forReel, int riser, int inY, bool lit, float lvl)
        {
            lit = lit && !(src >= 2 && src <= 4 && src - 1 > prints);
            if (src == 0) wire({fp(94, 76), fp(104, 76), fp(104, 182), fp(riser, 182), fp(riser, inY), fp(349, inY)}, lit, lvl);
            else if (src == 1) wire({fp(wx + ww, 114), fp(riser, 114), fp(riser, inY), fp(349, inY)}, lit, lvl);
            else if (src <= 4)
            {
                const int cy = pcy[static_cast<size_t>(src - 2)];
                wire({fp(88, cy), fp(riser, cy), fp(riser, inY), fp(349, inY)}, lit, lvl);
            }
            else if (forReel) wire({fp(496, 206), fp(509, 206), fp(509, 172), fp(riser, 172), fp(riser, inY), fp(349, inY)}, lit, lvl);
            else wire({fp(496, 88), fp(506, 88), fp(506, 172), fp(riser, 172), fp(riser, inY), fp(349, inY)}, lit, lvl);
        };
        feed(ri, true, 328, ry + 30, f.reel, level(Node::reelIn));
        feed(si, false, 338, sy + 30, f.stretch, level(Node::stretchIn));
        if (ri == 5 && si == 5) cv.text("LOOP", 420, 170, 8, pal::red, false, 1);
        // machine outputs into the sum, the sum into OUT
        wire({fp(wx + ww, 114), fp(316, 114), fp(316, 168), fp(516, 168)}, lw > 0.001f, level(Node::warp) * lw, false);
        wire({fp(496, 88), fp(516, 88)}, lr > 0.001f, level(Node::reel) * lr, false);
        wire({fp(496, 206), fp(516, 206)}, ls > 0.001f, level(Node::stretch) * ls, false);
        cv.rect(515, 84, 4, 126, pal::ink);
        cv.text("SUM", 517, 80, 7, pal::ink, false, 1);
        wire({fp(519, 148), fp(535, 148)}, lw + lr + ls > 0.001f, level(Node::out));
        // jacks on top of the wires
        jack(94, 76, true);
        for (size_t k = 0; k < 3; ++k) jack(88, pcy[k], static_cast<int>(k) < prints);
        jack(wx - 1, 88, true);
        jack(wx + ww, 114, f.warp);
        jack(rx - 1, ry + 30, f.reel);
        jack(rx + rw, ry + 30, f.reel);
        jack(sx - 1, sy + 30, f.stretch);
        jack(sx + sw, sy + 30, f.stretch);
        cv.text("fader = level into SUM", 616, 290, 8, pal::dg, false, 2);
    }

    void liquid(int x, int y, int w, int h, float factor, float level)
    {
        using namespace warpUI;
        const auto slow = 1.2f - factor;
        const auto amp = std::min(1.0f, 0.25f + level * 6);
        for (int c = 0; c < w; ++c)
            for (int r = 0; r < h; ++r)
            {
                const auto f = 0.5f + 0.5f * std::sin(c * 0.05f * slow + r * 0.3f + spin * 0.6f) * std::cos(r * 0.11f - c * 0.02f + spin * 0.2f);
                cv.sh(x + c, y + r, f * 0.75f * amp * (0.3f + 0.7f * r / static_cast<float>(h)), pal::ink);
            }
    }

    void reelArt(size_t i, int x, int y, int w, int h, float v)
    {
        using namespace warpUI;
        switch (i)
        {
            case 0:
            {
                cv.rect(x, y + 8, w, h - 16, pal::ink);
                for (int k = x + 2; k < x + w; k += 5) cv.rect(k, y + 9, 2, 1, pal::white);
                const int gw = std::max(3, static_cast<int>(v * v * (w - 4)));
                cv.frame(x + 2, y + 11, gw, h - 22, pal::white);
                cv.rect(x + 2 + gw, y + 6, 1, h - 12, pal::red);
                break;
            }
            case 1:
            {
                cv.frame(x, y + 8, w, h - 16, pal::ink);
                const int X = x + 2 + static_cast<int>(v * (w - 14));
                cv.rect(X, y + 10, 10, h - 20, pal::red);
                cv.line(x + 2, y + h / 2.0f, X, y + h / 2.0f, pal::grey, 2);
                break;
            }
            case 2:
            {
                const auto sp = (v - 0.5f) * 4;
                const int cx = x + w / 2, cy = y + h / 2;
                reelWheel(cx - 16, cy, std::min(h / 2 - 1, 13), 0.6f, -spin * sp);
                reelWheel(cx + 16, cy, std::min(h / 2 - 1, 13), 0.4f, -spin * sp);
                const int ax = sp >= 0 ? cx + 34 : cx - 34, dir = sp >= 0 ? 1 : -1;
                cv.line(cx - 30, y + 2, cx + 30, y + 2, pal::ink);
                cv.line(ax - dir * 8, y + 2, ax, y + 2, pal::red);
                cv.line(ax, y + 2, ax - dir * 3, y - 1, pal::red);
                cv.line(ax, y + 2, ax - dir * 3, y + 5, pal::red);
                break;
            }
            case 3:
            {
                const int n = 2 + roundToInt(v * 8);
                for (int k = 0; k < n; ++k)
                {
                    const int gx = x + k * (w - 22) / std::max(1, n - 1);
                    const auto off = v > 0.6f ? static_cast<int>(std::sin(k * 2.3f + std::floor(spin * 2)) * (v - 0.6f) * 12) : 0;
                    hann(gx, y + h - 2 + off, 22, h - 6, 0.3f, off != 0 ? pal::red : pal::ink);
                }
                break;
            }
            case 4:
            {
                const int n = std::max(1, std::min(8, p.reel.splicesUsed()));
                const int c = std::min(n - 1, static_cast<int>(v * n));
                for (int k = 0; k < n; ++k)
                {
                    const int X = x + k * (w / n);
                    if (k == c) cv.rect(X + 1, y + 6, w / n - 2, h - 12, pal::red);
                    else cv.frame(X + 1, y + 6, w / n - 2, h - 12, pal::ink);
                }
                break;
            }
            default:
            {
                const int sx = x + static_cast<int>(w * (1 - v));
                cv.srect(x + 2, y + 4, sx - x - 3, h - 8, 0.4f, pal::ink);
                cv.frame(x + 2, y + 4, std::max(2, sx - x - 3), h - 8, pal::ink);
                cv.rect(sx + 1, y + 4, x + w - sx - 3, h - 8, pal::red);
                cv.line(sx, y, sx, y + h - 1, pal::ink);
            }
        }
    }

    void stretchArt(size_t i, int x, int y, int w, int h, float v)
    {
        using namespace warpUI;
        if (i == 0)
        {
            // a short wave pulled long: the red span is one second of input
            const auto f = std::pow(2.0f, v * 6.0f);
            const int span = std::max(2, static_cast<int>(w / f));
            const auto cycles = 12.0f / std::sqrt(f);
            float last = 0;
            for (int k = 0; k < w; ++k)
            {
                const auto a = y + (h - 6) / 2.0f - std::sin(k / static_cast<float>(w) * cycles * 6.2831f) * ((h - 6) / 2.0f - 2);
                if (k > 0) cv.line(x + k - 1.0f, last, static_cast<float>(x + k), a, pal::ink);
                last = a;
            }
            cv.rect(x, y + h - 4, span, 3, pal::red);
            cv.line(x + span, y + h - 3, x + w - 1, y + h - 3, pal::grey, 2);
        }
        else if (i == 1)
        {
            const int n = 5;
            const int sel = std::clamp(static_cast<int>(v * 4.99f), 0, 4);
            for (int k = 0; k < n; ++k)
            {
                const int ww = 6 + k * (w - 10) / 5;
                hann(x + (w - ww) / 2, y + h - 2, ww, h - 4 - (n - k) * 2, k == sel ? 0.6f : 0.0f, k == sel ? pal::red : pal::lg);
            }
        }
        else
        {
            const int mid = x + w / 2;
            for (int k = 0; k < h; ++k)
            {
                const auto a = std::sin(k * 0.4f + spin) * (w / 4.0f);
                cv.p(mid - w / 4.0f + a * (1 - v) * 0.2f - v * w * 0.2f, y + k, pal::ink);
                cv.p(mid + w / 4.0f - a * 0.2f + v * w * 0.2f, y + k, pal::red);
            }
        }
    }

    void drawReel()
    {
        using namespace warpUI;
        const auto& reel = p.reel;
        static const std::array<const char*, 6> src {"IN", "WARP", "P1", "P2", "P3", "STRETCH"};
        windowBox(6, 26, 624, 180, "REEL", String("cut · organize · gene  ·  input ") + src[static_cast<size_t>(std::clamp(roundToInt(param("reelIn")), 0, 5))]);
        bandChip(400, 28, 40, reel.isRecording() ? "STOP REC" : "REC", reel.isRecording(), recB, "rec: record the reel's input. a new reel cuts itself at transients, over an old one sos decides what stays");
        bandChip(444, 28, 44, "SPLICE", false, spliceB, "splice: cut the reel where the gene plays now");
        bandChip(492, 28, 66, "CLEAR SPLICES", false, clearB, "clear splices: one long splice again");
        bandChip(562, 28, 64, "ERASE REEL", false, eraseB, "erase: empty the reel");
        measuring(10, 40, 616, 162);
        const int len = std::max(1, reel.recorded());
        const auto rc = p.shownReel;
        const auto speed = (rc.speed - 0.5f) * 4;
        const auto pos = reel.head();
        reelWheel(52, 84, 34, 0.75f - pos * 0.4f, -spin * speed);
        reelWheel(588, 84, 34, 0.35f + pos * 0.4f, -spin * speed);
        cv.line(52, 50, 92, 62, pal::ink); cv.line(588, 50, 548, 62, pal::ink);
        cv.line(52, 118, 92, 104, pal::ink); cv.line(588, 118, 548, 104, pal::ink);
        const int x0 = 92, x1 = 548, y0 = 62, y1 = 104, W2 = x1 - x0;
        cv.rect(x0, y0, W2, y1 - y0, pal::ink);
        for (int x = x0 + 3; x < x1 - 2; x += 6) { cv.rect(x, y0 + 2, 3, 2, pal::white); cv.rect(x, y1 - 4, 3, 2, pal::white); }
        if (reel.recorded() > 0)
            for (int x = x0; x < x1; ++x)
            {
                const auto a = std::min(1.0f, reel.peak((x - x0) / static_cast<float>(W2), (x - x0 + 1) / static_cast<float>(W2)) * 1.6f) * 14 + 1;
                for (int j = static_cast<int>(-a); j < static_cast<int>(a); ++j) cv.sh(x, 83 + j, 0.55f * (1 - std::abs(j) / (a + 3)), pal::white);
            }
        else cv.text(reel.isRecording() ? "RECORDING ..." : "EMPTY REEL · press REC", 320, 86, 10, pal::grey, false, 1);
        const int n = reel.splicesUsed();
        const int cs = reel.splice(rc.organize);
        for (int k = 1; k < n; ++k)
        {
            const int X = x0 + static_cast<int>(static_cast<long long>(reel.spliceStart(k)) * W2 / len);
            cv.line(X - 3, y0, X + 3, y1 - 1, pal::white);
            cv.rect(X - 2, y0 + 8, 5, 26, pal::red);
            cv.frame(X - 2, y0 + 8, 5, 26, pal::ink);
        }
        if (reel.recorded() > 0)
        {
            const int sa = x0 + static_cast<int>(static_cast<long long>(reel.spliceStart(cs)) * W2 / len);
            const int sb = x0 + static_cast<int>(static_cast<long long>(reel.spliceEnd(cs)) * W2 / len);
            cv.line(sa, y0 - 4, sb, y0 - 4, pal::red); cv.line(sa, y0 - 4, sa, y0 - 1, pal::red); cv.line(sb, y0 - 4, sb, y0 - 1, pal::red);
            cv.line(sa, y1 + 3, sb, y1 + 3, pal::red);
            const auto gl = std::max(3.0f, (sb - sa) * rc.gene * rc.gene);
            const auto gs = sa + (sb - sa - gl) * rc.slide;
            cv.frame(static_cast<int>(gs), y0 + 6, static_cast<int>(gl), y1 - y0 - 12, pal::white);
            const int PX = x0 + static_cast<int>(pos * W2);
            cv.line(PX, y0 - 2, PX, y1 + 1, pal::red);
            cv.rect(PX - 1, y0 - 4, 3, 3, pal::red);
            if (reel.isRecording())
            {
                const int RX = x0 + static_cast<int>(reel.recordPosition() * W2);
                cv.rect(RX - 1, y1 + 1, 3, 3, pal::red);
            }
        }
        for (int k = 0; k < std::min(n, 16); ++k)
        {
            const auto mid = (reel.spliceStart(k) + reel.spliceEnd(k)) / 2.0f / len;
            const int X = x0 + static_cast<int>(mid * W2);
            cv.rect(X - 7, y1 + 6, 14, 8, k == cs ? pal::red : pal::white);
            cv.frame(X - 7, y1 + 6, 14, 8, pal::ink);
            cv.text(String(k + 1).paddedLeft('0', 2), static_cast<float>(X), y1 + 12.3f, 8, k == cs ? pal::white : pal::ink, false, 1);
        }
        reg(10, 44, 616, 80, reelObj, "the reel: tape between two spools. red tape = splices, white box = the gene, red line = playhead");
        // GENE window
        station(92, 126, 200, 70, "GENE  ·  overlap and scatter");
        {
            const int x = 92, y = 135, w = 200, h = 61;
            const int gn = 2 + roundToInt(rc.morph * 9);
            const auto gw = std::max(12.0f, 20 + rc.gene * 40);
            for (int k = 0; k < gn; ++k)
            {
                const auto gx = x + 6 + k * (w - 12 - gw) / std::max(1, gn - 1);
                const auto off = rc.morph > 0.6f ? std::sin(k * 2.3f + std::floor(spin * 2)) * (rc.morph - 0.6f) * 30 : 0.0f;
                hann(static_cast<int>(gx), static_cast<int>(y + h - 6 + off), static_cast<int>(gw), h - 24, 0.35f + 0.3f * (k % 2), off != 0 ? pal::red : pal::ink);
            }
        }
        // ORGANIZE carousel, free on the paper
        cv.text("ORGANIZE", 314, 132, 9, pal::dg);
        const int cx = 360, cy = 166, slots = std::max(1, std::min(n, 12));
        for (int k = 0; k < slots; ++k)
        {
            const auto a = (k - cs) / static_cast<float>(slots) * 6.2831853f - 1.5707963f;
            const int X = cx + static_cast<int>(std::cos(a) * 30), Y = cy + static_cast<int>(std::sin(a) * 16);
            const bool on = k == cs;
            cv.rect(X - 5, Y - 3, 12, 9, pal::ink);
            cv.rect(X - 6, Y - 4, 12, 9, on ? pal::red : pal::white);
            cv.frame(X - 6, Y - 4, 12, 9, pal::ink);
            for (int j = 0; j < 3; ++j) cv.p(X - 3 + j * 3, Y + 2, on ? pal::white : pal::ink);
        }
        cv.circ(cx, cy, 4, pal::ink, true);
        // SOS heads, free on the paper
        cv.text("SOS", 430, 132, 9, pal::dg);
        const int hx = 468, hy = 142;
        cv.line(424, hy, 560, hy, pal::ink); cv.line(424, hy + 3, 560, hy + 3, pal::ink);
        cv.srect(425, hy + 1, 135, 2, 0.5f, pal::ink);
        cv.rect(hx - 10, hy + 5, 20, 18, pal::ink); cv.rect(hx - 7, hy + 5, 14, 14, pal::dg); cv.rect(hx - 1, hy + 4, 2, 3, pal::white);
        cv.rect(hx + 16, hy + 5, 20, 18, pal::ink); cv.rect(hx + 19, hy + 5, 14, 14, pal::dg);
        cv.text("REC", static_cast<float>(hx), hy + 30.0f, 8, reel.isRecording() ? pal::red : pal::dg, false, 1);
        cv.text("PLAY", hx + 26.0f, hy + 30.0f, 8, pal::dg, false, 1);
        if (reel.isRecording()) cv.rect(hx - 2, hy - 4, 4, 4, pal::red);
        cv.srect(424, hy + 38, static_cast<int>(136 * (1 - rc.sos)), 6, 0.5f, pal::ink);
        cv.rect(424 + static_cast<int>(136 * (1 - rc.sos)), hy + 38, static_cast<int>(136 * rc.sos), 6, pal::ink);
        cv.text("LIVE", 424, hy + 52.0f, 8, pal::dg);
        cv.text("REEL", 560, hy + 52.0f, 8, pal::dg, false, 2);

        windowBox(6, 210, 624, 88, "TAPE", "gene · slide · speed · morph · organize · sos");
        cv.text("bracket = morph range", 624, 218.4f, 10, pal::white, false, 2);
        for (size_t i = 0; i < 6; ++i) tile(i, 12 + static_cast<int>(i) * 103, 226, 99, 68);
    }

    void drawStretch()
    {
        using namespace warpUI;
        static const std::array<const char*, 6> src {"IN", "WARP", "P1", "P2", "P3", "REEL"};
        const auto sc = p.shownStretch;
        windowBox(6, 26, 624, 180, "STRETCH", String("slow · smear · surface  ·  input ") + src[static_cast<size_t>(std::clamp(roundToInt(param("stretchIn")), 0, 5))]);
        bandChip(562, 28, 64, sc.hold ? "HOLDING" : "HOLD", sc.hold, holdB, "hold: stop writing new input. the surface keeps circling through what is on the tape");
        measuring(10, 40, 616, 162);
        // the input tape, newest on the right; the read head trails behind it
        cv.text("INPUT TAPE · 20 S", 18, 50, 8, pal::dg);
        cv.rect(18, 56, 600, 22, pal::ink);
        for (int x = 0; x < 600; ++x)
        {
            const auto a = (0.3f + 0.5f * std::abs(std::sin(x * 0.11f + (sc.hold ? 0 : spin * 3)) * std::cos(x * 0.023f))) * 9;
            for (int j = static_cast<int>(-a); j < static_cast<int>(a); ++j) cv.sh(18 + x, 67 + j, 0.5f, pal::white);
        }
        const int head = 18 + 600 - 4 - static_cast<int>(std::min(1.0f, p.stretch.headPosition()) * 596);
        const int win = std::max(3, static_cast<int>(p.stretch.seconds(sc.window) / 20.0 * 600));
        cv.frame(head - win, 54, win, 26, pal::red);
        cv.frame(head - win - 1, 53, win + 2, 28, pal::red);
        cv.text("READ HEAD  " + String(std::pow(2.0f, sc.factor * 6.0f), 1) + "x SLOWER", static_cast<float>(head + 4), 88, 8, pal::red);
        // the window is pulled into a long surface
        const int sx = 120, sy = 102, sw = 400, sh = 92;
        cv.line(head - win, 80, sx, sy, pal::red, 2);
        cv.line(head, 80, sx + sw, sy, pal::red, 2);
        station(sx - 2, sy - 9, sw + 4, sh + 9, "SURFACE");
        liquid(sx, sy, sw, sh, sc.factor, p.stretch.shownLevel());
        for (int k = 0; k < sh; k += 2)
        {
            const auto off = static_cast<int>(sc.spread * 12 * std::sin(k * 0.2f + spin));
            cv.p(sx + 4 + off + 6, sy + k, pal::red);
            cv.p(sx + sw - 6 - off - 6, sy + k, pal::red);
        }
        reg(10, 44, 616, 158, reelObj, "stretch: the red window is read from the tape and smeared into the surface below");

        windowBox(6, 210, 624, 88, "SURFACE", "stretch · window · spread");
        cv.text("bracket = morph range", 624, 218.4f, 10, pal::white, false, 2);
        for (size_t i = 0; i < 3; ++i) tile(i, 12 + static_cast<int>(i) * 206, 226, 202, 68);
    }

    // ---------- sections ----------
    void drawTopBar()
    {
        using namespace warpUI;
        cv.line(0, 22, GW - 1, 22, pal::line);
        cv.text("dvd.warp", 6, 15.5f, 17, pal::white, true);
        cv.text(JucePlugin_VersionString, 57, 15.5f, 11, pal::soft);
        const int follow = roundToInt(param("follow"));
        cv.text("FOLLOW", 84, 14.2f, 10, pal::soft);
        static const std::array<const char*, 3> fl {"OFF", "WALK", "SKIP"};
        static const std::array<const char*, 3> fh {"follow off: the reader plays freely",
                                                     "walk: sixteenths step across the generations",
                                                     "skip: every sixteenth picks a new generation and cell"};
        for (int k = 0; k < 3; ++k) button(116 + k * 28, 6, 26, fl[static_cast<size_t>(k)], follow == k ? 1 : 0, follow0 + k, fh[static_cast<size_t>(k)]);
        button(200, 6, 30, "ALIGN", follow != 2 ? 3 : param("align") > 0.5f ? 1 : 0, alignB, "align: skip keeps the host's sixteenth and only changes the layer");
        const bool captured = (p.flags.load() & 1) != 0;
        button(244, 6, 56, captured ? "SOURCE HELD" : "CAPTURE", captured ? 3 : 2, captureB, "capture: hold up to four beats of input on the source disc");
        button(306, 6, 30, "DEMO", 0, demoB, "demo: load the demo loop onto the source disc");
        button(342, 6, 56, "BACK TO INPUT", 0, liveB, "back to input: empty the source and warp the live input again");
        static const std::array<const char*, 4> tabs {"OVERVIEW", "WARP", "REEL", "STRETCH"};
        static const std::array<int, 4> tx {404, 450, 480, 510}, tw {44, 28, 28, 36};
        for (int k = 0; k < 4; ++k)
            button(tx[static_cast<size_t>(k)], 6, tw[static_cast<size_t>(k)], tabs[static_cast<size_t>(k)], page == k ? 1 : 0, page0 + k,
                   k == 0 ? "overview: connect sounds and machines" : String("open ") + tabs[static_cast<size_t>(k)]);
        const bool host = p.hasTransport.load();
        const bool paused = host ? p.hostHold.load() : !p.localPlay.load();
        button(548, 6, 52, host ? (paused ? "FOLLOW HOST" : "HOLD DECK") : (paused ? "PLAY" : "PAUSE"),
               !paused && p.playing.load() ? 1 : 0, playB, "play: start or pause locally, or hold the deck while the host plays");
        cv.text(host ? "HOST" : "LOCAL", 634, 14.2f, 10, pal::soft, false, 2);
    }

    void drawDeck()
    {
        using namespace warpUI;
        const auto flags = p.flags.load();
        const bool held = (flags & 1) != 0, captured = held || p.liveSource.load(), printing = (flags & 4) != 0;
        const int prints = captured ? flags >> 3 : 0;
        const int follow = roundToInt(param("follow"));
        const int act = std::clamp(p.shownLayer.load(), 0, 3);
        const int step = p.shownSlice.load();
        const bool tailPatch = param("patch") > 0.5f;
        windowBox(6, 26, 624, 180, "DECK", {});
        const String layerName = act == 0 ? String("SOURCE") : "P" + String(act);
        cv.text(captured ? "reading " + layerName + String::fromUTF8("  ·  ") + (follow == 1 ? "WALK  " : follow == 2 ? "SKIP  " : "")
                               + (follow > 0 ? "STEP " : "SECTOR ") + String(step + 1).paddedLeft('0', 2) + " / 16"
                         : String("ready for input"), 56, 34.6f, 10, pal::white);
        const bool tail = param("printTail") > 0.5f;
        const int src = roundToInt(param("print"));
        bandChip(392, 28, 44, "FREEZE", p.frozenSpectrum.load() && captured, freezeB, "freeze: hold the spectrum of the selected disc");
        bandChip(440, 28, 46, printing ? "FINISH" : "PRINT >", printing, printB, "print: record the chosen tap onto the next disc");
        bandChip(490, 28, 36, tail ? "TAIL" : src == 1 ? "SPEC" : src == 2 ? "READ" : "MIX", false, printSrc, "print source: what gets burned, mix, spectrum, reader or tail. click to cycle");
        bandChip(530, 28, 96, tailPatch ? "TAIL > LAYER" : "SPECTRUM > POS", false, patchB, "patch: spectrum bends the reader, or the tail picks the next layer. click to switch");
        measuring(10, 40, 616, 162);

        const auto d = discs();
        const auto readPhase = p.readPosition.load();
        const auto readMark = follow > 0 ? (step + 0.5f) / 16.0f : readPhase;
        const auto progress = p.printProgress.load();
        const int pending = printing ? std::min(3, prints + 1) : -1;
        static const std::array<uint32_t, 4> types {pal::ink, pal::green, pal::cyan, pal::mag};
        for (int k = 3; k >= 1; --k)
        {
            const auto dk = d[static_cast<size_t>(k)];
            const bool have = k <= prints;
            const bool reading = have && k == act;
            disc(110, dk.cy, dk.rx, dk.ry, spin * (reading ? 1.0f : 0.3f), k * 1.7f, reading, types[static_cast<size_t>(k)],
                 have || k == pending ? 1 : 2, readMark, k == pending ? progress : 0.0f);
            cv.rect(22, dk.cy - 5, 16, 9, reading ? pal::red : have ? pal::white : pal::well);
            cv.frame(22, dk.cy - 5, 16, 9, hovered(tag0 + k) ? pal::red : have ? pal::ink : pal::grey);
            cv.text("P" + String(k), 30, dk.cy + 1.7f, 9, reading ? pal::white : have ? pal::ink : pal::grey, false, 1);
            reg(22, dk.cy - 5, 16, 9, tag0 + k, "P" + String(k) + ": click to choose this disc for freeze");
            if (have)
            {
                const bool solo = p.soloLayer.load() == k;
                cv.rect(11, dk.cy - 5, 9, 9, solo ? pal::red : pal::chip);
                cv.frame(11, dk.cy - 5, 9, 9, hovered(solo1 + k - 1) ? pal::red : pal::ink);
                cv.text("S", 15.5f, dk.cy + 1.7f, 9, solo ? pal::white : pal::ink, false, 1);
                reg(11, dk.cy - 5, 9, 9, solo1 + k - 1, "solo: listen to this print alone. overrides morph Y");
            }
            if (p.freezeLayer.load() == k && captured) cv.rect(40, dk.cy - 1, 3, 3, pal::cyan);
        }
        cv.line(14, 100, 206, 100, pal::grey, 2);
        cv.text("PRINTS · burned from the out", 40, 106.4f, 8, pal::dg);
        disc(110, d[0].cy, d[0].rx, d[0].ry, spin * (act == 0 ? 1.0f : 0.3f), 0, captured && act == 0, pal::ink,
             captured ? 0 : 2, readMark, 0);
        cv.rect(10, 41, 48, 11, act == 0 && captured ? pal::red : pal::ink);
        cv.frame(10, 41, 48, 11, hovered(tag0) ? pal::red : pal::ink);
        cv.text("SOURCE", 34, 48.8f, 10, pal::white, false, 1);
        reg(10, 41, 48, 11, tag0, "source: the pressed master. click to choose it for freeze");
        if (p.freezeLayer.load() == 0 && captured) cv.rect(60, 45, 3, 3, pal::cyan);
        cv.text(held ? "CAPTURED INPUT" : captured ? "LIVE INPUT · CAPTURE holds it" : "WAITING FOR INPUT · or DEMO", 66, 49, 8, pal::ink);
        reg(30, 52, 180, 140, discArea, follow > 0 ? "drag sideways to offset the step" : "drag around the disc to move the reader");

        // reader beam from the disc being read
        if (captured)
        {
            const auto a = d[static_cast<size_t>(act)];
            const int lx = 110 + a.rx;
            cv.line(lx - 14, a.cy - 2, 214, a.cy - 2, pal::red);
            cv.line(214, a.cy - 2, 214, 88, pal::red);
            cv.rect(lx - 16, a.cy - 3, 3, 3, pal::red);
        }
        drawReader();
        drawFreezeWindow(captured);
        drawBlend();
        drawSmear();
        // morph tags under the stations
        const std::array<std::pair<size_t, int>, 4> tags {{{0, 240}, {4, 330}, {5, 404}, {6, 476}}};
        for (const auto& [i, x] : tags)
        {
            const auto dv = depthOf(i);
            cv.rect(x, 122, 28, 9, pal::red);
            cv.frame(x, 122, 28, 9, pal::ink);
            cv.text("M" + String(dv >= 0 ? "+" : "") + String(roundToInt(dv * 100)), x + 14.0f, 128.7f, 8, pal::white, false, 1);
        }
        const auto arrow = [this](int x0, int x1, int y)
        {
            cv.line(x0, y, x1, y, pal::ink);
            cv.line(x1 - 2, y - 2, x1, y, pal::ink);
            cv.line(x1 - 2, y + 2, x1, y, pal::ink);
        };
        arrow(289, 295, 86); arrow(367, 373, 86); arrow(437, 445, 86);
        drawOut();
        cv.line(518, 86, 523, 86, pal::ink);
        // print return path
        const int ox = 524, ow = 98, py = 194;
        const int target = std::min(3, prints + 1);
        const auto pd = d[static_cast<size_t>(target)];
        const auto pathColour = printing ? pal::red : pal::ink;
        cv.line(ox + ow / 2, 144, ox + ow / 2, py, pathColour);
        cv.line(ox + ow / 2, py, 206, py, pathColour);
        cv.line(206, py, 206, pd.cy + 2, pathColour);
        cv.line(206, pd.cy + 2, 110 + pd.rx + 2, pd.cy + 2, pathColour);
        cv.rect(380, py - 5, 64, 10, printing ? pal::red : pal::white);
        cv.frame(380, py - 5, 64, 10, pal::ink);
        cv.text(printing ? "WRITING " + String(roundToInt(progress * 100)) + "%" : String("PRINT > P") + String(target),
                412, py + 2.0f, 9, printing ? pal::white : pal::ink, false, 1);
        // control path
        const bool flash = tailFlash > 0;
        if (tailPatch)
        {
            cv.line(500, 112, 500, 182, flash ? pal::red : pal::grey, 2);
            cv.line(500, 182, 214, 182, flash ? pal::red : pal::grey, 2);
            cv.rect(286, 178, 92, 9, pal::well);
            cv.text("TAIL > NEXT LAYER", 332, 184.5f, 9, flash ? pal::red : pal::dg, false, 1);
        }
        else
        {
            const auto c = p.frozenSpectrum.load() ? pal::red : pal::grey;
            cv.line(330, 120, 330, 140, c, 2);
            cv.line(330, 140, 255, 140, c, 2);
            cv.line(255, 140, 255, 106, c, 2);
            cv.rect(260, 136, 66, 9, pal::well);
            cv.text("SPECTRUM > POS", 293, 142.5f, 8, c == pal::red ? pal::red : pal::dg, false, 1);
        }
        cv.line(580, 152, 590, 152, pal::ink);
        cv.text("AUDIO", 593, 154.5f, 8, pal::dg);
        cv.line(580, 162, 590, 162, pal::red, 2);
        cv.text("CONTROL", 593, 164.5f, 8, pal::dg);
    }

    void drawReader()
    {
        using namespace warpUI;
        const int x0 = 222, x1 = 288, ry = 56, ty = 80;
        cv.text("READER", x0, 49, 9, hovered(readerObj) ? pal::red : pal::dg);
        cv.line(x0, ry, x1, ry, pal::ink);
        cv.line(x0, ry + 3, x1, ry + 3, pal::ink);
        for (int x = x0; x <= x1; x += 6) { cv.p(x, ry + 1, pal::grey); cv.p(x, ry + 2, pal::grey); }
        cv.rect(x0 - 1, ry - 2, 2, 8, pal::ink);
        cv.rect(x1, ry - 2, 2, 8, pal::ink);
        for (int j = 0; j < 12; ++j)
            for (int x = x0; x <= x1; ++x)
            {
                const auto ph = (x - trackScroll) * 0.45f + j * 0.9f;
                const bool pit = std::sin(ph) > 0.2f && std::sin(ph * 0.31f + j) > -0.4f;
                if (j == 0 || j == 11) cv.p(x, ty + j, pal::ink);
                else if (pit && j % 3 != 0) cv.p(x, ty + j, pal::ink);
                else cv.sh(x, ty + j, 0.12f, pal::ink);
            }
        const int sx = x0 + 6 + static_cast<int>(p.readPosition.load() * (x1 - x0 - 12));
        cv.rect(sx - 9, ry - 4, 20, 13, pal::ink);
        cv.rect(sx - 10, ry - 5, 20, 13, pal::ink);
        cv.rect(sx - 8, ry - 3, 16, 9, pal::dg);
        for (int yy = -3; yy <= 3; ++yy)
            for (int xx = -3; xx <= 3; ++xx)
            {
                const auto r = std::hypot(static_cast<float>(xx), static_cast<float>(yy));
                if (r < 3.5f) cv.p(sx + xx, ry + 1 + yy, r < 1.5f ? pal::white : pal::grey);
            }
        cv.line(sx, ry + 8, sx, ty + 5, pal::red);
        cv.line(sx - 1, ry + 9, sx - 3, ty + 1, pal::red);
        cv.line(sx + 1, ry + 9, sx + 3, ty + 1, pal::red);
        cv.rect(sx - 2, ty + 4, 5, 4, pal::red);
        cv.text(String(p.readSpeed.load(), 2) + "x", x1, 104, 8, pal::dg, false, 2);
        reg(x0, 44, x1 - x0, 64, readerObj, "READER: the sled rides the rail and its red beam reads the track. position moves the sled, rate moves the track");
    }

    void drawFreezeWindow(bool captured)
    {
        using namespace warpUI;
        const int x = 296, y = 54, w = 68, h = 64;
        cv.rect(x + 3, y + 3, w, h, pal::ink);
        cv.rect(x, y, w, h, pal::win);
        cv.frame(x, y, w, h, hovered(freezeObj) ? pal::red : pal::ink);
        cv.rect(x + 1, y + 1, w - 2, 8, pal::red);
        cv.line(x + 1, y + 9, x + w - 2, y + 9, pal::ink);
        cv.rect(x + 3, y + 3, 4, 4, pal::white);
        cv.text("FREEZE", x + 10.0f, y + 7.3f, 9, pal::white);
        cv.rect(x + 3, y + 12, w - 6, h - 15, pal::ink);
        if (!p.frozenSpectrum.load())
        {
            cv.line(x + 6, y + h - 8, x + w - 7, y + h - 8, pal::grey);
            cv.text(captured ? "CLICK" : "EMPTY", x + w / 2.0f, y + 36.0f, 8, pal::grey, false, 1);
        }
        else
            for (int r = 0; r < 9; ++r)
            {
                const auto& bins = ridges[static_cast<size_t>((ridgeHead + 9 - 1 - r) % 9)];
                const int by = y + h - 6 - r * 5;
                float q = 0;
                for (int c = 0; c < w - 10; ++c)
                {
                    const auto b = bins[static_cast<size_t>(c * 24 / (w - 10))];
                    const auto Y = by - b * 9;
                    if (c > 0)
                    {
                        for (int yy = static_cast<int>(std::min(q, Y)); yy < by; ++yy) cv.p(x + 5 + c, yy, pal::ink);
                        cv.line(x + 4 + c, q, x + 5 + c, Y, r == 0 ? pal::red : pal::white);
                    }
                    q = Y;
                }
            }
        reg(x, y, w, h, freezeObj, "FREEZE: each line is a held spectrum, stacked like ice, the newest red. click to freeze the selected disc");
    }

    void drawBlend()
    {
        using namespace warpUI;
        const int x = 374, y = 66, w = 62, h = 40;
        cv.rect(x + 3, y + 3, w, h, pal::ink);
        cv.rect(x, y, w, h, pal::win);
        cv.frame(x, y, w, h, hovered(blendObj) ? pal::red : pal::ink);
        for (const auto& [sx, sy] : std::array<std::pair<int, int>, 4>{{{x + 3, y + 3}, {x + w - 4, y + 3}, {x + 3, y + h - 4}, {x + w - 4, y + h - 4}}})
        {
            cv.p(sx, sy, pal::ink); cv.p(sx - 1, sy, pal::dg); cv.p(sx + 1, sy, pal::dg); cv.p(sx, sy - 1, pal::dg); cv.p(sx, sy + 1, pal::dg);
        }
        cv.text("BLEND", x + w / 2.0f, y + 8.5f, 8, pal::ink, false, 1);
        cv.text("R", x + 6.0f, y + 24.0f, 8, pal::ink);
        cv.text("S", x + w - 10.0f, y + 24.0f, 8, pal::red);
        cv.rect(x + 12, y + 19, w - 24, 3, pal::ink);
        for (int k = 0; k <= 8; ++k)
        {
            const int X = x + 12 + k * (w - 24) / 8;
            cv.line(X, y + 25, X, y + (k % 4 == 0 ? 29 : 27), pal::ink);
        }
        const int fx = x + 12 + static_cast<int>(p.shownBlend.load() * (w - 24));
        cv.rect(fx - 3, y + 14, 7, 13, pal::ink);
        cv.rect(fx - 2, y + 15, 5, 11, pal::white);
        cv.line(fx, y + 15, fx, y + 25, pal::red);
        cv.srect(x + 4, y + 32, fx - x - 4, 5, 0.45f, pal::ink);
        cv.rect(fx, y + 32, x + w - 4 - fx, 5, pal::red);
        reg(x, y, w, h, blendObj, "BLEND: a crossfader. left = reader, right = frozen spectrum");
    }

    void drawSmear()
    {
        using namespace warpUI;
        const int x0 = 446, y0 = 64;
        cv.text("SMEAR", x0, 49, 9, hovered(smearObj) ? pal::red : pal::dg);
        const auto v = p.shownSmear.load();
        for (int k = 5; k >= 0; --k)
        {
            const int X = x0 + static_cast<int>(k * (5 + v * 6)), Y = y0 + static_cast<int>(k * (2 + v * 3));
            const auto lv = k == 0 ? 1.0f : std::max(0.08f, 0.7f - k * 0.12f) * (0.4f + v);
            for (int c = 0; c < 26; ++c)
            {
                const auto A = std::abs(trace[static_cast<size_t>(c * 4)]) * 22 + 1;
                for (int j = static_cast<int>(-A); j < static_cast<int>(A); ++j)
                {
                    if (k == 0) cv.p(X + c, Y + 12 + j, c % 2 ? pal::ink : pal::dg);
                    else cv.sh(X + c, Y + 12 + j, lv * (1 - std::abs(j) / (A + 2)), pal::ink);
                }
            }
            if (k == 1) cv.frame(X - 1, Y, 28, 25, tailFlash > 0 ? pal::red : pal::grey);
        }
        for (int k = 0; k < static_cast<int>(v * 120); ++k)
        {
            const auto s = static_cast<float>((k * 9301 + 49297) % 233280) / 233280.0f;
            const auto s2 = static_cast<float>((k * 49297 + 9301) % 233280) / 233280.0f;
            cv.sh(x0 + 30 + s * 40, y0 + 20 + s2 * 26, 0.6f, pal::ink);
        }
        reg(x0, 44, 72, 70, smearObj, "SMEAR: every cut leaves echoes that drift away and dissolve");
    }

    void drawOut()
    {
        using namespace warpUI;
        const int ox = 524, oy = 46, ow = 98, oh = 96;
        station(ox, oy, ow, oh, "OUT");
        // scrolling spectrum, newest on the right; red where the deck changed the input
        const int cols = ow - 6;
        for (int c = 0; c < cols; ++c)
        {
            const auto& col = waterfall[static_cast<size_t>((column + c * history / cols) % history)];
            for (int b = 0; b < bands; ++b)
            {
                const int y = oy + 12 + (bands - 1 - b) * 3;
                for (int k = 0; k < 3; ++k)
                {
                    if (col.heat[static_cast<size_t>(b)] > 0.5f && col.level[static_cast<size_t>(b)] > 0.2f) cv.sh(ox + 3 + c, y + k, 0.8f, pal::red);
                    else cv.sh(ox + 3 + c, y + k, col.level[static_cast<size_t>(b)], pal::ink);
                }
            }
        }
        // peak meters
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto db = Decibels::gainToDecibels(peaks[static_cast<size_t>(ch)], -48.0f);
            const int active = jlimit(0, 6, roundToInt((db + 48) / 8));
            for (int s = 0; s < 6; ++s)
                cv.rect(ox + 4 + ch * 6, oy + oh - 4 - s * 3, 4, 2, s >= active ? pal::lg : s >= 5 ? pal::red : pal::ink);
        }
        reg(ox, oy, ow, oh, outObj, "OUT: scrolling spectrum of what you hear. red = what the deck added to the input");
    }

    void drawMachines()
    {
        using namespace warpUI;
        windowBox(6, 210, 624, 88, "MACHINES", "reader · spectrum · tail");
        cv.text("bracket = morph range", 624, 218.4f, 10, pal::white, false, 2);
        for (size_t i = 0; i < 7; ++i) tile(i, 12 + static_cast<int>(i) * 88, 226, 84, 68);
    }

    void drawMorph()
    {
        using namespace warpUI;
        const auto flags = p.flags.load();
        const bool kept = (flags & 2) != 0;
        windowBox(6, 302, 624, 92, "MORPH", page == 0 ? "each machine has its own morph · field = WARP" : page == 2 ? "REEL only · X tidy > scattered"
                                             : page == 3 ? "STRETCH only · X still > molten" : "WARP only · X clean > broken · Y source > newest");
        const int memory = roundToInt(param("memory"));
        bandChip(412, 304, 54, kept ? "LOOP KEPT" : "KEEP LAST", kept, keepB, "keep: loop your last morph moves and deck moves. touch to take over, it carries on after");
        static const std::array<const char*, 3> ml {"1", "2", "4"};
        for (int k = 0; k < 3; ++k) bandChip(470 + k * 14, 304, 12, ml[static_cast<size_t>(k)], memory == k, mem0 + k, "loop length in bars for keep");
        bandChip(516, 304, 40, "STOP", false, stopB, "stop: release the kept loop");
        cv.text(kept ? (p.playing.load() ? "LOOP PLAYING" : "LOOP HELD") : "BUFFER LIVE", 624, 310.4f, 9, pal::white, false, 2);
        cv.rect(10, 316, 614, 74, pal::white);
        cv.frame(10, 316, 614, 74, pal::ink);
        const auto mx = morphOf(page == 0 ? 1 : page), my = p.shownMorphY.load();
        const bool hasY = page <= 1;
        const auto gst = p.gestureState.load();
        const bool handKept = (gst & 1) != 0;
        const int top = 319, lh = 9;
        const auto lanes = knobCount();
        for (size_t i = 0; i < lanes; ++i)
        {
            const int y = top + static_cast<int>(i) * lh;
            const int id = lane0 + static_cast<int>(i);
            const bool hv = hovered(id) || hovered(tile0 + static_cast<int>(i)) || dragId == id;
            cv.text(knob(i).lane, 14, y + 6.5f, 8, hv ? pal::red : pal::ink);
            cv.rect(44, y + 3, 3, 3, knob(i).colour);
            const auto b = page == 0 ? 0.0f : baseOf(i), dv = page == 0 ? 1.0f : depthOf(i);
            for (int x = 0; x < laneW; ++x)
            {
                const auto v = jlimit(0.0f, 1.0f, b + dv * x / (laneW - 1.0f));
                for (int j = 0; j < lh - 2; ++j) cv.sh(laneX + x, y + j, v * (page == 0 ? 0.45f : 0.85f), hv ? pal::red : pal::ink);
            }
            if (page == 0)
            {
                // the machine's own morph position
                const int MX = laneX + static_cast<int>(eff(i) * (laneW - 1));
                cv.rect(MX - 1, y - 1, 3, lh, pal::red);
                cv.frame(MX - 3, y, 7, lh - 2, pal::ink);
                cv.text(String(roundToInt(eff(i) * 100)), laneX + laneW + 2.0f, y + 6.5f, 8, pal::red);
                reg(10, y, laneX + laneW - 10, lh, id, String(knob(i).help));
            }
            else
                reg(10, y, laneX + laneW - 10, lh, id, String("lane ") + knob(i).name
                    + ": dither = its value along morph X. drag up or down to set how far morph moves it");
        }
        const int LX = laneX + static_cast<int>(mx * (laneW - 1));
        if (page != 0) {
        cv.line(LX, 317, LX, 388, pal::red);
        cv.line(LX + 1, 317, LX + 1, 388, pal::red);
        for (int i = 0; i < static_cast<int>(lanes); ++i)
        {
            const int y = top + i * lh + lh / 2 - 2;
            cv.rect(LX - 2, y, 6, 4, pal::red);
            cv.frame(LX - 2, y, 6, 4, pal::ink);
        }
        reg(laneX - 4, 316, laneW + 8, 74, laser, String("morph X: drag the laser. only ") + (page == 2 ? "REEL" : page == 3 ? "STRETCH" : "WARP") + " moves");
        // re-register lanes on top of the laser area only at the label column, so lanes stay draggable
        for (int i = 0; i < static_cast<int>(lanes); ++i) reg(10, top + i * lh, laneX - 12, lh, lane0 + i, "lane: drag up or down to set the morph depth");
        }

        // XY morph field
        const int fx = padX, fy = padY, fw = padW, fh = padH;
        const int prints = (flags & 1) != 0 || p.liveSource.load() ? flags >> 3 : 0;
        for (int b = 0; b < 4; ++b)
        {
            const int y = fy + fh - (b + 1) * fh / 4;
            cv.srect(fx, y, fw, fh / 4, b == 0 ? 0.04f : 0.06f + b * 0.05f, b <= prints ? pal::ink : pal::lg);
        }
        cv.frame(fx - 1, fy - 1, fw + 2, fh + 2, hovered(pad) ? pal::red : pal::ink);
        for (int b = 1; b < 4; ++b)
        {
            const int y = fy + fh - b * fh / 4;
            for (int x = fx; x < fx + fw; x += 2) cv.p(x, y, pal::lg);
        }
        static const std::array<const char*, 4> gens {"SRC", "P1", "P2", "P3"};
        const int solo = p.shownSolo.load();
        for (int b = 0; b < 4; ++b)
            cv.text(gens[static_cast<size_t>(b)], fx + fw + 4.0f, fy + fh - b * fh / 4.0f - 4.5f, 8,
                    b == solo ? pal::red : b <= prints ? pal::dg : pal::lg);
        for (size_t k = 1; hasY && k < trail.size(); ++k)
        {
            const auto a = trail[(trailHead + k - 1) % trail.size()], c = trail[(trailHead + k) % trail.size()];
            cv.line(fx + a.x * (fw - 1), fy + fh - 1 - a.y * (fh - 1), fx + c.x * (fw - 1), fy + fh - 1 - c.y * (fh - 1), pal::grey);
        }
        if (hasY && handKept && p.gesturePathReady.load())
        {
            // the kept hand movement: a red dotted loop, with the playhead running along it
            Point<float> prev;
            for (size_t k = 0; k <= p.gesturePath.size(); ++k)
            {
                const auto& g = p.gesturePath[k % p.gesturePath.size()];
                const Point<float> q {fx + g[0].load() * (fw - 1), fy + fh - 1 - g[1].load() * (fh - 1)};
                if (k > 0) cv.line(prev.x, prev.y, q.x, q.y, pal::red, 2);
                prev = q;
            }
        }
        const int cx = fx + static_cast<int>(mx * (fw - 1)), cy = fy + fh - 1 - static_cast<int>(my * (fh - 1));
        cv.line(cx, fy, cx, fy + fh - 1, pal::red, 1);
        if (hasY)
        {
            cv.line(fx, cy, fx + fw - 1, cy, pal::red, 1);
            cv.rect(cx - 3, cy - 3, 7, 7, pal::red);
            cv.frame(cx - 3, cy - 3, 7, 7, pal::ink);
        }
        else cv.rect(cx - 1, fy, 3, fh, pal::red);
        reg(fx - 1, fy - 1, fw + 20, fh + 2, pad, hasY ? "WARP morph field: X = clean to broken, Y = source to newest print. the grey trail is your last moves"
                                                       : "morph: drag left or right. only this machine moves");
        const int rx = 556;
        cv.text("X", rx, 327, 9, pal::dg);
        cv.text(String(roundToInt(mx * 100)), 620, 327, 10, pal::ink, false, 2);
        cv.text("clean > broken", rx, 335, 8, pal::dg);
        cv.text("Y", rx, 349, 9, pal::dg);
        cv.text(hasY ? (solo == 0 ? String("SOURCE") : "P" + String(solo)) : String("WARP ONLY"), 620, 349, 10, hasY ? pal::red : pal::grey, false, 2);
        cv.text(hasY ? "source > newest" : "generation", rx, 357, 8, pal::dg);
        cv.text("KEEP", rx, 371, 9, pal::dg);
        cv.text(handKept ? String(1 << memory) + " BAR" : String("LIVE"), 620, 371, 10, handKept ? pal::red : pal::ink, false, 2);
        cv.text(p.soloLayer.load() > 0 ? "S button holds Y" : (gst & 2) != 0 ? "your hand has it" : handKept ? "hand loop playing" : "touch to take over", rx, 379, 8, pal::dg);
    }

    void drawStatus()
    {
        using namespace warpUI;
        drawPresetBar();
        cv.line(0, 411, GW - 1, 411, pal::line);
        static const std::array<const char*, 4> pageHelp {
            "overview: connect sounds and machines. pick each machine's input, the faders set what reaches OUT",
            "WARP: one source, three printed generations. morph X bends WARP, Y travels through the generations",
            "reel: cut, organize and replay a sound as genes. REC fills the reel, it cuts itself at transients",
            "stretch: a sound slowed until it becomes a still surface. HOLD keeps what is on the tape"};
        String help = pageHelp[static_cast<size_t>(std::clamp(page, 0, 3))];
        for (auto it = regions.rbegin(); it != regions.rend(); ++it)
            if (it->id == hover) { help = it->help; break; }
        if (dropTarget >= 0) help = "drop: the file becomes " + targetName(dropTarget);
        else if (dropNoteFrames > 0) { --dropNoteFrames; help = dropNote; }
        cv.text("> " + help, 6, 421, 11, pal::white);
    }

    int dropTarget = -1;
    String dropNote;
    int dropNoteFrames = 0;
    // 0 source, 1-3 prints, 4 reel
    int targetFor(int id) const
    {
        using namespace warpUI;
        if (id >= pDisc0 && id < pDisc0 + 3) return id - pDisc0 + 1;
        if (id >= del0 && id < del0 + 3) return id - del0 + 1;
        if (id >= tag0 + 1 && id < tag0 + 4) return id - tag0;
        if (id >= solo1 && id < solo1 + 3) return id - solo1 + 1;
        if (id == reelObj && page != 3) return 4;
        if (id == open0 + 1 || id == level0 + 1 || (id >= reelIn0 && id < reelIn0 + 6)) return 4;
        if (page == 2) return 4;
        return 0;
    }
    static String targetName(int t) { return t == 4 ? String("the REEL") : t == 0 ? String("the source (IN)") : "P" + String(t); }
    void loadFile(const File& file, int target)
    {
        AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<AudioFormatReader> reader(formats.createReaderFor(file));
        if (reader == nullptr || reader->sampleRate <= 0) { dropNote = "could not read " + file.getFileName(); dropNoteFrames = 90; return; }
        const auto seconds = target == 4 ? 60.0 : 16.0;
        const auto n = static_cast<int>(std::min<int64>(reader->lengthInSamples, static_cast<int64>(seconds * reader->sampleRate)));
        AudioBuffer<float> buffer(2, std::max(1, n));
        reader->read(&buffer, 0, n, 0, true, true);
        std::vector<warp::Stereo> frames(static_cast<size_t>(n));
        const auto* l = buffer.getReadPointer(0);
        const auto* r = reader->numChannels > 1 ? buffer.getReadPointer(1) : l;
        for (int i = 0; i < n; ++i) frames[static_cast<size_t>(i)] = {l[i], r[i]};
        const auto ratio = p.currentRate() / reader->sampleRate;
        std::vector<warp::Stereo> resampled(static_cast<size_t>(std::ceil(n * ratio)) + 1);
        resampled.resize(static_cast<size_t>(warp::resampleInto(frames, ratio, resampled)));
        if (resampled.size() < static_cast<size_t>(warp::fftSize)) { dropNote = file.getFileName() + " is too short"; dropNoteFrames = 90; return; }
        p.dropSample(target, resampled);
        dropNote = file.getFileName() + " is now " + targetName(target)
                 + (n < reader->lengthInSamples ? " (first " + String(roundToInt(seconds)) + " s)" : String());
        dropNoteFrames = 120;
    }

    // ---------- presets ----------
    int presetIndex = 0;
    void loadPreset(int index)
    {
        p.applyPreset(index);
        presetIndex = p.currentPreset();
        repaint();
    }
    void presetMenu()
    {
        PopupMenu menu;
        const auto& list = presets();
        for (size_t i = 0; i < list.size(); ++i)
            menu.addItem(static_cast<int>(i) + 1, list[i].name, true, static_cast<int>(i) == presetIndex);
        menu.showMenuAsync(PopupMenu::Options().withTargetScreenArea(localAreaToGlobal(Rectangle<int>(112, 798, 160, 20))),
                           [safe = Component::SafePointer<Editor>(this)](int chosen)
                           {
                               if (safe != nullptr && chosen > 0) safe->loadPreset(chosen - 1);
                           });
    }
    void drawPresetBar()
    {
        using namespace warpUI;
        presetIndex = p.currentPreset();
        const auto& list = presets();
        const auto& now = list[static_cast<size_t>(std::clamp(presetIndex, 0, static_cast<int>(list.size()) - 1))];
        cv.text("PRESET", 6, 406.2f, 10, pal::soft);
        button(44, 398, 12, "<", 0, presetPrev, "previous preset");
        button(58, 398, 84, now.name, 1, presetName, "presets: click for the list. each one is written for one sound goal");
        button(144, 398, 12, ">", 0, presetNext, "next preset");
        cv.text(now.goal, 162, 406.2f, 10, pal::white);
        cv.text("drop audio on IN, P1-P3 or REEL", 634, 406.2f, 9, pal::soft, false, 2);
    }

    // ---------- analysis ----------
    void timerCallback() override
    {
        spin += 0.05f;
        flow += 0.9f;
        for (size_t n = 0; n < shown.size(); ++n) shown[n] = std::max(p.nodeLevel[n].load(std::memory_order_relaxed), shown[n] * 0.88f);
        trackScroll += p.readSpeed.load() * 3.0f;
        const auto tailNow = p.tailEvent.load();
        tailFlash = tailNow != lastTail ? 8 : std::max(0, tailFlash - 1);
        lastTail = tailNow;
        if (++frameCount % 6 == 0 && p.frozenSpectrum.load())
        {
            for (size_t b = 0; b < 24; ++b) ridges[ridgeHead][b] = jlimit(0.0f, 1.0f, p.spectrumBins[b].load(std::memory_order_relaxed));
            ridgeHead = (ridgeHead + 1) % 9;
        }
        if (frameCount % 2 == 0)
        {
            trail[trailHead] = {p.shownMorphX.load(), p.shownMorphY.load()};
            trailHead = (trailHead + 1) % trail.size();
        }
        p.motionQueue.read(p.motionQueue.getNumReady());
        analyse();
        repaint();
    }

    void analyse()
    {
        const auto read = p.monitorQueue.read(p.monitorQueue.getNumReady());
        if (read.blockSize1 + read.blockSize2 == 0) return;
        const auto last = read.blockSize2 != 0 ? read.startIndex2 + read.blockSize2 - 1 : read.startIndex1 + read.blockSize1 - 1;
        const auto& frame = p.monitorFrames[static_cast<size_t>(last)];
        for (auto& pk : peaks) pk *= 0.85f;
        for (const auto& pair : frame.output)
        {
            peaks[0] = std::max(peaks[0], std::abs(pair.l));
            peaks[1] = std::max(peaks[1], std::abs(pair.r));
        }
        outLevel = std::max(peaks[0], peaks[1]);
        for (size_t i = 0; i < frame.input.size(); ++i)
        {
            const auto windowGain = 0.5f - 0.5f * std::cos(tau * static_cast<float>(i) / MonitorFrame::size);
            spectrum[i] = 0.5f * (frame.output[i].l + frame.output[i].r) * windowGain;
            difference[i] = spectrum[i] - 0.5f * (frame.input[i].l + frame.input[i].r) * windowGain;
        }
        for (size_t i = 0; i < trace.size(); ++i) trace[i] = 0.5f * (frame.output[i * 8].l + frame.output[i * 8].r);
        fft.performFrequencyOnlyForwardTransform(spectrum.data(), true);
        fft.performFrequencyOnlyForwardTransform(difference.data(), true);
        auto& col = waterfall[static_cast<size_t>(column)];
        for (int b = 0; b < bands; ++b)
        {
            const auto logBin = [](int band) { return roundToInt(std::pow(MonitorFrame::size / 2.0f, static_cast<float>(band) / bands)); };
            const auto first = logBin(b);
            const auto lastBin = std::max(first + 1, logBin(b + 1));
            const auto intensity = [&](const auto& values)
            {
                const auto peak = *std::max_element(values.begin() + first, values.begin() + lastBin);
                const auto db = Decibels::gainToDecibels(4.0f * peak / MonitorFrame::size, -65.0f);
                return jlimit(0.0f, 1.0f, (db + 65) / 58);
            };
            col.level[static_cast<size_t>(b)] = intensity(spectrum);
            col.heat[static_cast<size_t>(b)] = intensity(difference);
        }
        column = (column + 1) % history;
    }

    struct Column { std::array<float, 32> level {}, heat {}; };
    static constexpr int history = 92, bands = 28;

    Processor& p;
    warpUI::Canvas cv;
    warpUI::ParamGesture gesture, yGesture {p};
    std::vector<warpUI::Region> regions;
    int hover = 0, dragId = 0, frameCount = 0, tailFlash = 0, column = 0;
    unsigned lastTail = 0;
    Point<float> dragStart;
    float dragValue = 0, spin = 0, trackScroll = 0, outLevel = 0;
    int page = 0; // the overview is the start page
    std::array<float, nodeCount> shown {};
    float flow = 0;
    std::array<std::array<float, 24>, 9> ridges {};
    size_t ridgeHead = 0;
    std::array<Point<float>, 48> trail {};
    size_t trailHead = 0;
    std::array<Column, history> waterfall {};
    std::array<float, 2> peaks {};
    std::array<float, 128> trace {};
    dsp::FFT fft {MonitorFrame::fftOrder};
    std::array<float, MonitorFrame::size * 2> spectrum {}, difference {};
};
