// Included by Plugin.cpp after Processor, inside the plugin's private namespace.
// 0.5 editor: everything graphic is drawn pixel by pixel on a 640 x 410 grid and shown at x2
// with nearest neighbour scaling. Text is drawn crisp at full resolution on top.
namespace warpUI
{
constexpr int GW = 640, GH = 410;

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

enum Id
{
    none = 0, follow0 = 1, alignB = 4, captureB, demoB, liveB, playB, freezeB, printB, printSrc, patchB,
    discArea, tag0, solo1 = tag0 + 4, tile0 = solo1 + 3, lane0 = tile0 + 7, laser = lane0 + 7, pad, keepB,
    mem0, stopB = mem0 + 3, readerObj, freezeObj, blendObj, smearObj, outObj
};

struct Region
{
    int x, y, w, h, id;
    String help;
};
} // namespace warpUI

class Editor final : public AudioProcessorEditor, private Timer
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
        drawDeck();
        drawMachines();
        drawMorph();
        drawStatus();
        cv.present(g);
    }

    void mouseMove(const MouseEvent& e) override
    {
        const auto* r = hit(e.position);
        hover = r != nullptr ? r->id : 0;
        const bool lane = hover >= warpUI::lane0 && hover < warpUI::lane0 + 7;
        const bool tile = hover >= warpUI::tile0 && hover < warpUI::tile0 + 7;
        setMouseCursor(hover == warpUI::laser ? MouseCursor::LeftRightResizeCursor
                       : lane ? MouseCursor::UpDownResizeCursor
                       : hover == warpUI::pad ? MouseCursor::CrosshairCursor
                       : tile ? MouseCursor::UpDownLeftRightResizeCursor
                       : hover != 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    }
    void mouseExit(const MouseEvent&) override { hover = 0; }

    void mouseDown(const MouseEvent& e) override
    {
        using namespace warpUI;
        const auto* r = hit(e.position);
        if (r == nullptr) return;
        const int id = r->id;
        const auto q = grid(e.position);
        dragId = 0;
        const auto flags = p.flags.load();
        const bool captured = (flags & 1) != 0;
        const int prints = captured ? flags >> 3 : 0;
        if (id >= follow0 && id < follow0 + 3) setChoice("follow", id - follow0);
        else if (id == alignB && roundToInt(param("follow")) == 2) setChoice("align", param("align") > 0.5f ? 0 : 1);
        else if (id == captureB && !captured) p.commands.fetch_or(capture);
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
        else if (id >= tile0 && id < tile0 + 7)
        {
            const auto& m = machines[static_cast<size_t>(id - tile0)];
            gesture.begin(m.base, m.midi);
            dragId = id; dragStart = q; dragValue = gesture.get();
        }
        else if (id >= lane0 && id < lane0 + 7)
        {
            gesture.begin(machines[static_cast<size_t>(id - lane0)].depth);
            dragId = id; dragStart = q; dragValue = gesture.get();
        }
        else if (id == laser || id == pad)
        {
            dragId = id;
            gesture.begin("morphX");
            if (id == pad) yGesture.begin("morphY");
            mouseDrag(e);
        }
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
        if (dragId >= tile0 && dragId < tile0 + 7)
            gesture.set(dragValue + ((q.x - dragStart.x) - (q.y - dragStart.y)) / 2.0f / (84 * 1.2f));
        else if (dragId >= lane0 && dragId < lane0 + 7)
            gesture.set(dragValue + (dragStart.y - q.y) / 80.0f);
        else if (dragId == laser) gesture.set((q.x - laneX) / (laneW - 1.0f));
        else if (dragId == pad)
        {
            gesture.set((q.x - padX) / (padW - 1.0f));
            yGesture.set((padY + padH - 1 - q.y) / (padH - 1.0f));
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
        if (r->id >= tile0 && r->id < tile0 + 7) id = machines[static_cast<size_t>(r->id - tile0)].base;
        if (r->id >= lane0 && r->id < lane0 + 7) id = machines[static_cast<size_t>(r->id - lane0)].depth;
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
    float baseOf(size_t i) const { return norm(warpUI::machines[i].base); }
    float depthOf(size_t i) const { return param(warpUI::machines[i].depth); }
    float eff(size_t i) const { return jlimit(0.0f, 1.0f, baseOf(i) + depthOf(i) * p.shownMorphX.load()); }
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
        cv.text(machines[i].name, x + 3.0f, y + 7.5f, 9, pal::ink);
        cv.text(fmt(i), x + w - 3.0f, y + 7.5f, 10, v > 0.75f ? pal::red : pal::ink, false, 2);
        art(i, x + 4, y + 11, w - 8, h - 22, v);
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
        reg(x, y, w, h, id, String(machines[i].help) + ". drag to set where it starts, double click resets");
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
        button(342, 6, 56, "BACK TO INPUT", 0, liveB, "back to input: empty the source and listen to the input again");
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
        const bool captured = (flags & 1) != 0, printing = (flags & 4) != 0;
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
        cv.text(captured ? "CAPTURED INPUT" : "EMPTY · press CAPTURE or DEMO", 66, 49, 8, pal::ink);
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
        windowBox(6, 302, 624, 92, "MORPH", "X clean > broken · Y source > newest");
        const int memory = roundToInt(param("memory"));
        bandChip(412, 304, 54, kept ? "LOOP KEPT" : "KEEP LAST", kept, keepB, "keep: loop your last morph moves and deck moves. touch to take over, it carries on after");
        static const std::array<const char*, 3> ml {"1", "2", "4"};
        for (int k = 0; k < 3; ++k) bandChip(470 + k * 14, 304, 12, ml[static_cast<size_t>(k)], memory == k, mem0 + k, "loop length in bars for keep");
        bandChip(516, 304, 40, "STOP", false, stopB, "stop: release the kept loop");
        cv.text(kept ? (p.playing.load() ? "LOOP PLAYING" : "LOOP HELD") : "BUFFER LIVE", 624, 310.4f, 9, pal::white, false, 2);
        cv.rect(10, 316, 614, 74, pal::white);
        cv.frame(10, 316, 614, 74, pal::ink);
        const auto mx = p.shownMorphX.load(), my = p.shownMorphY.load();
        const auto gst = p.gestureState.load();
        const bool handKept = (gst & 1) != 0;
        const int top = 319, lh = 9;
        for (size_t i = 0; i < 7; ++i)
        {
            const int y = top + static_cast<int>(i) * lh;
            const int id = lane0 + static_cast<int>(i);
            const bool hv = hovered(id) || hovered(tile0 + static_cast<int>(i)) || dragId == id;
            cv.text(machines[i].lane, 14, y + 6.5f, 8, hv ? pal::red : pal::ink);
            cv.rect(44, y + 3, 3, 3, machines[i].colour);
            const auto b = baseOf(i), dv = depthOf(i);
            for (int x = 0; x < laneW; ++x)
            {
                const auto v = jlimit(0.0f, 1.0f, b + dv * x / (laneW - 1.0f));
                for (int j = 0; j < lh - 2; ++j) cv.sh(laneX + x, y + j, v * 0.85f, hv ? pal::red : pal::ink);
            }
            reg(10, y, laneX + laneW - 10, lh, id, String("lane ") + machines[i].name
                + ": dither = its value along morph X. drag up or down to set how far morph moves it");
        }
        const int LX = laneX + static_cast<int>(mx * (laneW - 1));
        cv.line(LX, 317, LX, 388, pal::red);
        cv.line(LX + 1, 317, LX + 1, 388, pal::red);
        for (int i = 0; i < 7; ++i)
        {
            const int y = top + i * lh + lh / 2 - 2;
            cv.rect(LX - 2, y, 6, 4, pal::red);
            cv.frame(LX - 2, y, 6, 4, pal::ink);
        }
        reg(laneX - 4, 316, laneW + 8, 74, laser, "morph X: drag the laser. every machine moves along its own range at once");
        // re-register lanes on top of the laser area only at the label column, so lanes stay draggable
        for (int i = 0; i < 7; ++i) reg(10, top + i * lh, laneX - 12, lh, lane0 + i, "lane: drag up or down to set the morph depth");

        // XY morph field
        const int fx = padX, fy = padY, fw = padW, fh = padH;
        const int prints = (flags & 1) != 0 ? flags >> 3 : 0;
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
        for (size_t k = 1; k < trail.size(); ++k)
        {
            const auto a = trail[(trailHead + k - 1) % trail.size()], c = trail[(trailHead + k) % trail.size()];
            cv.line(fx + a.x * (fw - 1), fy + fh - 1 - a.y * (fh - 1), fx + c.x * (fw - 1), fy + fh - 1 - c.y * (fh - 1), pal::grey);
        }
        if (handKept && p.gesturePathReady.load())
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
        cv.line(fx, cy, fx + fw - 1, cy, pal::red, 1);
        cv.rect(cx - 3, cy - 3, 7, 7, pal::red);
        cv.frame(cx - 3, cy - 3, 7, 7, pal::ink);
        reg(fx - 1, fy - 1, fw + 20, fh + 2, pad, "morph field: X = clean to broken, Y = source to newest print. the grey trail is your last moves");
        const int rx = 556;
        cv.text("X", rx, 327, 9, pal::dg);
        cv.text(String(roundToInt(mx * 100)), 620, 327, 10, pal::ink, false, 2);
        cv.text("clean > broken", rx, 335, 8, pal::dg);
        cv.text("Y", rx, 349, 9, pal::dg);
        cv.text(solo == 0 ? String("SOURCE") : "P" + String(solo), 620, 349, 10, pal::red, false, 2);
        cv.text("source > newest", rx, 357, 8, pal::dg);
        cv.text("KEEP", rx, 371, 9, pal::dg);
        cv.text(handKept ? String(1 << memory) + " BAR" : String("LIVE"), 620, 371, 10, handKept ? pal::red : pal::ink, false, 2);
        cv.text(p.soloLayer.load() > 0 ? "S button holds Y" : (gst & 2) != 0 ? "your hand has it" : handKept ? "hand loop playing" : "touch to take over", rx, 379, 8, pal::dg);
    }

    void drawStatus()
    {
        using namespace warpUI;
        cv.line(0, 397, GW - 1, 397, pal::line);
        String help = "WARP: one source, three printed generations. morph X bends every machine, Y travels through the generations";
        for (auto it = regions.rbegin(); it != regions.rend(); ++it)
            if (it->id == hover) { help = it->help; break; }
        cv.text("> " + help, 6, 407, 11, pal::white);
    }

    // ---------- analysis ----------
    void timerCallback() override
    {
        spin += 0.05f;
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
    float dragValue = 0, spin = 0, trackScroll = 0;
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
