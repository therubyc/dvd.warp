// Included by Plugin.cpp after Processor, inside the plugin's private namespace.
namespace warpUI
{
const Colour desk{0xff0000aa}, deskDot{0xff3333cc}, rule{0xff5555ff}, soft{0xffaaaaff};
const Colour ink{0xff000000}, white{0xffffffff}, red{0xffaa0000}, window{0xffc0c0c0};
const Colour well{0xffd0d0d0}, chip{0xffe6e6e6}, grey{0xff888888}, grid{0xffb4b4b4};

void text(Graphics& g, Colour colour, float height, const String& value, Rectangle<int> bounds,
          Justification align = Justification::centredLeft, bool title = false)
{
    g.setColour(colour);
    g.setFont(FontOptions(title ? "Inter" : "JetBrains Mono", height, Font::plain)
                 .withFallbacks({title ? "Segoe UI" : "Consolas"}));
    g.drawText(value, bounds, align, true);
}

void frame(Graphics& g, Rectangle<int> bounds, const String& title, const String& detail = {})
{
    g.setColour(ink);
    g.fillRect(bounds.translated(4, 4));
    g.setColour(window);
    g.fillRect(bounds);
    g.setColour(ink);
    g.drawRect(bounds, 1);
    auto bar = bounds.reduced(1).removeFromTop(22);
    g.setColour(red);
    g.fillRect(bar);
    g.setColour(white);
    g.fillRect(bar.getX() + 8, bar.getY() + 7, 8, 8);
    text(g, white, 13, title, bar.withTrimmedLeft(24), Justification::centredLeft, true);
    text(g, white, 11, detail, bar.reduced(10, 0), Justification::centredRight);
}

void box(Graphics& g, Rectangle<int> area, Colour fill, Colour border = ink)
{
    g.setColour(fill);
    g.fillRect(area);
    g.setColour(border);
    g.drawRect(area, 1);
}

void line(Graphics& g, Point<int> a, Point<int> b, Colour colour, int scale = 1)
{
    g.setColour(colour);
    int dx = std::abs(b.x - a.x), dy = -std::abs(b.y - a.y);
    int sx = a.x < b.x ? 1 : -1, sy = a.y < b.y ? 1 : -1, err = dx + dy;
    for (;;)
    {
        g.fillRect(a.x * scale, a.y * scale, scale, scale);
        if (a == b) break;
        const int e = 2 * err;
        if (e >= dy) { err += dy; a.x += sx; }
        if (e <= dx) { err += dx; a.y += sy; }
    }
}

class Look final : public LookAndFeel_V4
{
public:
    Look()
    {
        setColour(PopupMenu::backgroundColourId, window);
        setColour(PopupMenu::textColourId, ink);
        setColour(PopupMenu::headerTextColourId, ink);
        setColour(PopupMenu::highlightedBackgroundColourId, red);
        setColour(PopupMenu::highlightedTextColourId, white);
        setColour(Label::textColourId, ink);
        setColour(TextEditor::textColourId, ink);
        setColour(TextEditor::backgroundColourId, white);
        setColour(TextEditor::highlightColourId, red);
        setColour(TextEditor::highlightedTextColourId, white);
        setColour(Slider::textBoxTextColourId, ink);
        setColour(Slider::textBoxBackgroundColourId, white);
        setColour(Slider::textBoxOutlineColourId, grid);
        setColour(Slider::textBoxHighlightColourId, red);
    }

    Font getComboBoxFont(ComboBox&) override { return mono(); }
    Font getPopupMenuFont() override { return mono(); }

    void drawButtonBackground(Graphics& g, Button& button, const Colour&, bool over, bool down) override
    {
        auto b = button.getLocalBounds();
        const bool active = button.getToggleState() || down;
        box(g, b, active ? red : (over ? white : chip), over || button.hasKeyboardFocus(true) ? red : ink);
    }

    void drawButtonText(Graphics& g, TextButton& button, bool, bool down) override
    {
        auto colour = button.isEnabled() ? (button.getToggleState() || down ? white : ink) : grey;
        text(g, colour, 12, button.getButtonText(), button.getLocalBounds().reduced(3, 0),
             Justification::centred);
    }

    void drawComboBox(Graphics& g, int w, int h, bool down, int, int, int, int, ComboBox& boxControl) override
    {
        box(g, {0, 0, w, h}, boxControl.isEnabled() ? chip : well,
            down || boxControl.hasKeyboardFocus(true) ? red : ink);
        const auto colour = boxControl.isEnabled() ? ink : grey;
        for (int i = 0; i < 4; ++i)
        {
            g.setColour(colour);
            g.fillRect(w - 17 + i, h / 2 - 2 + i, 7 - 2 * i, 1);
        }
    }

    void drawLinearSlider(Graphics& g, int x, int y, int w, int h, float position,
                          float, float, Slider::SliderStyle, Slider& slider) override
    {
        const auto middle = y + h / 2;
        g.setColour(grid);
        g.fillRect(x, middle, w, 1);
        const auto origin = slider.getMinimum() < 0 ? x + w / 2 : x;
        const auto end = roundToInt(position);
        g.setColour(slider.isEnabled() ? red : grey);
        g.fillRect(std::min(origin, end), middle - 1, std::abs(end - origin), 2);
        g.setColour(slider.isEnabled() ? ink : grey);
        g.fillRect(end - 2, middle - 5, 4, 10);
    }

    Label* createSliderTextBox(Slider& slider) override
    {
        auto* label = LookAndFeel_V4::createSliderTextBox(slider);
        label->setColour(Label::textColourId, ink);
        label->setColour(TextEditor::textColourId, ink);
        label->setFont(mono());
        return label;
    }

private:
    static Font mono() { return Font(FontOptions("JetBrains Mono", 12.0f, Font::plain).withFallbacks({"Consolas"})); }
};


float parameter(const Processor& p, const char* id)
{
    return p.state.getRawParameterValue(id)->load();
}

void stroke(Graphics& g, Point<float> start, Point<float> end, Colour colour, float width = 2)
{
    g.setColour(colour);
    g.drawLine(start.x, start.y, end.x, end.y, width);
}

void wire(Graphics& g, std::initializer_list<Point<float>> corners, Colour colour, bool dotted)
{
    auto start = corners.begin();
    for (auto end = start + 1; end != corners.end(); start = end++)
    {
        if (!dotted) { stroke(g, *start, *end, colour); continue; }
        const float distance = start->getDistanceFrom(*end);
        for (auto offset = 0.0f; offset < distance; offset += 10)
        {
            const auto delta = *end - *start;
            stroke(g, *start + delta * (offset / distance),
                   *start + delta * (std::min(offset + 5, distance) / distance), colour);
        }
    }
}

void marker(Graphics& g, Point<float> at, float radius, Colour centre, Colour edge)
{
    const Rectangle<float> b{at.x - radius, at.y - radius, radius * 2, radius * 2};
    g.setColour(centre);
    g.fillRect(b);
    g.setColour(edge);
    g.drawRect(b, 1);
}

Point<float> onRing(Point<float> centre, float rx, float ry, float phase)
{
    const float angle = (phase - 0.25f) * tau;
    return centre + Point<float>{rx * std::cos(angle), ry * std::sin(angle)};
}

void arc(Graphics& g, Point<float> centre, float rx, float ry, float begin, float end, Colour colour)
{
    Path path;
    path.startNewSubPath(onRing(centre, rx, ry, begin));
    for (int i = 1; i <= 32; ++i)
        path.lineTo(onRing(centre, rx, ry, begin + (end - begin) * i / 32.0f));
    g.setColour(colour);
    g.strokePath(path, PathStrokeType(2));
}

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
        value->beginChangeGesture();
        releaseMidi();
    }

    void set(float normalized)
    {
        if (value == nullptr) return;
        value->setValueNotifyingHost(jlimit(0.0f, 1.0f, normalized));
        releaseMidi();
    }

    void end()
    {
        if (value != nullptr) value->endChangeGesture();
        value = nullptr;
    }

private:
    void releaseMidi() const { if (mask != 0) p.releaseMidi.fetch_or(mask); }
    Processor& p;
    RangedAudioParameter* value = nullptr;
    unsigned mask = 0;
};

class StackView final : public Component, public SettableTooltipClient
{
public:
    explicit StackView(Processor& owner) : p(owner), gesture(owner)
    {
        setTooltip("drag the record to move the reader, or drag the pitch arm up and down");
    }

    void tick()
    {
        const auto freeze = p.freezeEvent.load();
        const auto tail = p.tailEvent.load();
        if (freeze != lastFreeze) freezeFlash = 9;
        if (tail != lastTail) tailFlash = 7;
        lastFreeze = freeze;
        lastTail = tail;
        freezeFlash = std::max(0, freezeFlash - 1);
        tailFlash = std::max(0, tailFlash - 1);
        repaint();
    }

    void paint(Graphics& g) override
    {
        box(g, getLocalBounds(), white);
        g.setColour(well);
        for (int y = 44; y < getHeight() - 34; y += 12)
            for (int x = 20; x < getWidth() - 18; x += 12) g.fillRect(x, y, 2, 2);

        const int flags = p.flags.load();
        const int prints = flags >> 3;
        const bool captured = (flags & 1) != 0;
        const bool running = p.playing.load();
        const bool following = parameter(p, "follow") > 0;
        const bool frozenSpectrum = p.frozenSpectrum.load() && captured;
        const bool tailPatch = parameter(p, "patch") > 0;
        const bool patchActive = parameter(p, "morph") == 0;
        const int selected = std::clamp(p.freezeLayer.load(), 0, prints);
        const int active = std::clamp(p.shownLayer.load(), 0, prints);
        const int slice = p.shownSlice.load();
        const auto speed = p.readSpeed.load();

        text(g, ink, 15, "WARP DECK", {20, 12, 214, 24}, Justification::centredLeft, true);
        text(g, grey, 11, "AUDIO    /    CONTROL  - - -", {482, 14, 238, 20}, Justification::centredRight);
        text(g, ink, 12, "SPECTRUM", {614, 48, 108, 16}, Justification::centred);
        text(g, ink, 12, "SMEAR / TAIL", {610, 338, 114, 18}, Justification::centred);

        if ((flags & 4) != 0)
        {
            const Point<float> pending{310, 402};
            arc(g, pending, 221, 55, 0, 1, grid);
            arc(g, pending, 221, 55, 0, p.printProgress.load(), red);
            const auto tap = p.printTap.load();
            const Point<float> from = tap == 1 ? Point<float>{665, 146}
                                            : (tap == 2 ? Point<float>{536, 306}
                                                        : (tap == 3 ? Point<float>{652, 386} : Point<float>{696, 464}));
            wire(g, {from, {578, from.y}, {578, 402}, {529, 402}}, red, false);
        }

        for (int row = 3; row >= 0; --row)
            drawDisc(g, row, captured && row <= prints, row == selected && captured,
                     row == active && captured, slice, following && running);

        const auto c = discCentre(active);
        const auto base = onRing(c, 209, 54, p.basePosition.load());
        const auto read = onRing(c, 209, 54, p.readPosition.load());
        const bool bends = captured && running && !tailPatch && std::abs(p.readBend.load()) > 0.0007f;
        if (frozenSpectrum)
        {
            const auto origin = p.freezeOrigin.load();
            if (origin >= 0)
            {
                const Point<float> source = onRing(discCentre(origin), 224, 59, 0.30f);
                wire(g, {source, {572, source.y}, {572, 104}, {618, 104}}, freezeFlash > 0 ? red : grey, false);
            }
            if (!tailPatch && patchActive)
                wire(g, {{620, 125}, {556, 125}, {556, read.y}, read}, bends ? red : grid, true);
        }
        if (tailPatch && patchActive)
        {
            const auto port = onRing(c, 224, 58, 0.24f);
            wire(g, {{620, 380}, {549, 380}, {549, port.y}, port},
                 running && tailFlash > 0 ? red : grey, true);
        }

        const Point<float> mixer{651, 258};
        if (captured)
            wire(g, {{c.x + 228, c.y + 10}, {590, c.y + 10}, {590, 258}, mixer},
                 running && p.shownBlend.load() < 0.98f ? ink : grid, false);
        if (frozenSpectrum)
            wire(g, {{665, 145}, {665, 242}}, running && p.shownBlend.load() > 0.02f ? ink : grid, false);
        wire(g, {{665, 274}, {665, 352}}, ink, false);
        wire(g, {{665, 408}, {665, 465}, {702, 465}}, ink, false);
        marker(g, {665, 258}, 13, white, ink);
        stroke(g, {658, 258}, {672, 258}, ink);
        stroke(g, {665, 251}, {665, 265}, ink);
        text(g, ink, 10, "MIX", {687, 249, 47, 19});
        text(g, ink, 10, "OUT", {702, 456, 30, 18});

        drawSpectrum(g, frozenSpectrum, running);
        drawTail(g);
        if (captured)
        {
            if (bends)
            {
                marker(g, base, 5, white, ink);
                stroke(g, base, read, red, 2);
            }
            const auto colour = running ? red : grey;
            g.setColour(colour);
            g.fillEllipse(read.x - 7, read.y - 7, 14, 14);
            stroke(g, read, {read.x, read.y - 19}, colour);
            marker(g, {read.x, read.y - 23}, 5, white, colour);
        }

        const auto rate = running ? speed : (parameter(p, "y") - 0.5f) * 4.0f;
        const Point<float> pivot{42, 454}, grip{77, 454 - 18 * std::clamp(rate, -2.0f, 2.0f)};
        stroke(g, {77, 412}, {77, 496}, grid);
        stroke(g, pivot, grip, ink, 4);
        marker(g, pivot, 6, white, ink);
        marker(g, grip, 8, rate == 0 ? white : red, ink);
        text(g, ink, 10, "RATE", {95, 445, 48, 19});
        if (!captured)
            text(g, ink, 13, "LOAD DEMO OR CAPTURE INPUT", {160, 456, 352, 24}, Justification::centred);
        else if (!running)
            text(g, grey, 12, "PAUSED", {260, 456, 148, 24}, Justification::centred);
        else
            text(g, ink, 11, (following ? "STEP " : "SECTOR ") + String(slice + 1).paddedLeft('0', 2),
                 {254, 456, 170, 24}, Justification::centred);
    }

    void mouseDown(const MouseEvent& e) override
    {
        if (e.x < 130 && e.y >= 405)
        {
            drag = Drag::rate;
            gesture.begin("y", 2);
        }
        else if (e.x >= 20 && e.x <= 151 && e.y >= 135 && e.y < 380)
        {
            const int row = std::clamp(roundToInt((e.y - 142.0f) / 75.0f), 0, 3);
            const auto flags = p.flags.load();
            if ((flags & 1) != 0 && row <= flags >> 3) p.freezeLayer.store(row);
            repaint();
            return;
        }
        else if (e.x >= 150 && e.x < 554 && e.y >= 63 && e.y <= 431)
        {
            drag = Drag::head;
            gesture.begin("x", 1);
        }
        else return;

        mouseDrag(e);
    }

    void mouseDrag(const MouseEvent& e) override
    {
        if (drag == Drag::rate)
        {
            auto rate = 0.5f + (454 - e.position.y) / 84;
            if (std::abs(rate - 0.5f) < 0.024f) rate = 0.5f;
            gesture.set(rate);
        }
        else if (drag == Drag::head)
        {
            if (parameter(p, "follow") > 0)
                gesture.set((e.position.x - 150) / 404);
            else
            {
                const auto centre = discCentre(0);
                const auto dx = (e.position.x - centre.x) / 224;
                const auto dy = (e.position.y - centre.y) / 58;
                if (std::abs(dx) + std::abs(dy) < 0.025f) return;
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
        drag = Drag::none;
        gesture.end();
    }

private:
    enum class Drag { none, head, rate };
    static Point<float> discCentre(int row) { return {310, 123.0f + 75.0f * row}; }

    void drawDisc(Graphics& g, int row, bool available, bool selected, bool active, int slice, bool stepping)
    {
        const auto centre = discCentre(row);
        const Rectangle<float> face{centre.x - 224, centre.y - 58, 448, 116};
        const auto colour = available ? ink : grid;
        const auto surface = available ? (active ? Colour{0xffeeeeee} : chip) : white;
        g.setColour(available ? grey : chip);
        g.fillEllipse(face.translated(0, 10));
        g.setColour(colour);
        g.drawEllipse(face.translated(0, 10), 1.5f);
        g.setColour(surface);
        g.fillEllipse(face);
        g.setColour(selected ? red : colour);
        g.drawEllipse(face, selected ? 2.5f : 1.5f);

        for (int ring = 0; ring < 4; ++ring)
        {
            g.setColour(grid);
            g.drawEllipse(face.reduced(29.0f + 33 * ring, 9.0f + 7 * ring), 1);
        }
        for (int step = 0; step < 16; ++step)
        {
            const auto phase = step / 16.0f;
            const auto in = onRing(centre, 193, 49, phase);
            const auto out = onRing(centre, 221, 56, phase);
            stroke(g, in, out, step % 4 == 0 ? colour : grid, 1);
        }
        if (active && stepping)
            arc(g, centre, 216, 55, (slice + 0.04f) / 16, (slice + 0.94f) / 16, red);

        const auto labelY = roundToInt(centre.y + 19);
        box(g, {20, labelY - 13, 69, 24}, selected ? red : white, available ? ink : grid);
        const auto label = row == 0 ? String("SOURCE") : "PRINT " + String(row);
        text(g, selected ? white : colour, 10, label, {23, labelY - 13, 63, 24}, Justification::centred);
    }

    void drawSpectrum(Graphics& g, bool hasSpectrum, bool running)
    {
        const Point<float> centre{665, 104};
        const auto level = hasSpectrum ? p.spectrumLevel.load() : 0.0f;
        const Rectangle<float> circle{625, 64, 80, 80};
        g.setColour(hasSpectrum ? chip : white);
        g.fillEllipse(circle);
        g.setColour(hasSpectrum ? ink : grey);
        g.drawEllipse(circle, 2);
        for (int i = 0; i < 24; ++i)
        {
            const auto phase = i / 24.0f;
            const auto magnitude = hasSpectrum ? p.spectrumBins[static_cast<size_t>(i)].load(std::memory_order_relaxed) : 0.0f;
            const auto length = 35.0f - 26.0f * magnitude;
            const auto colour = magnitude > 0.015f && ((running && level > 0.02f) || freezeFlash > 0)
                              ? red : grid;
            stroke(g, onRing(centre, length, length, phase), onRing(centre, 37, 37, phase), colour, 2);
        }
    }

    void drawTail(Graphics& g)
    {
        const auto smear = p.shownSmear.load();
        const auto colour = p.tailColour.load();
        const bool active = p.playing.load() && p.tailSignal.load();
        for (int i = 0; i < 4; ++i)
        {
            const float size = 10 + i * (6 + 4 * smear);
            g.setColour(active && i < roundToInt(4 * colour) ? red : grid);
            g.drawEllipse(665 - size, 380 - size * 0.62f, size * 2, size * 1.24f, i == 0 ? 2.0f : 1.0f);
        }
        marker(g, {665, 380}, 4, active ? ink : white, ink);
    }

    Processor& p;
    ParamGesture gesture;
    Drag drag = Drag::none;
    unsigned lastFreeze = 0, lastTail = 0;
    int freezeFlash = 0, tailFlash = 0;
};

enum class Diagram { bend, route, blend, smear, seam, transposition };

void drawDiagram(Graphics& g, Rectangle<int> area, Diagram diagram, float value, float effective)
{
    // Geometry is drawn in a shared 280 x 105 coordinate system.
    Graphics::ScopedSaveState saved(g);
    g.addTransform(AffineTransform::scale(area.getWidth() / 280.0f, area.getHeight() / 105.0f)
                       .translated(static_cast<float>(area.getX()), static_cast<float>(area.getY())));
    const Colour activeColour = red;
    const auto live = jlimit(0.0f, 1.0f, effective);

    switch (diagram)
    {
        case Diagram::bend:
        {
            const Point<float> c{140, 62};
            arc(g, c, 107, 34, 0.79f, 1.21f, grid);
            arc(g, c, 94, 26, 0.79f, 1.21f, ink);
            const auto nominal = onRing(c, 107, 34, 1);
            const auto actual = onRing(c, 107, 34, 1 + live * 0.22f);
            const auto grip = onRing(c, 125, 43, 1 + value * 0.22f);
            wire(g, {nominal, {nominal.x, 79}, {actual.x, 79}, actual}, grid, true);
            marker(g, nominal, 5, white, ink);
            marker(g, actual, 6, live > 0.001f ? activeColour : ink, ink);
            stroke(g, grip, onRing(c, 84, 23, 1 + value * 0.22f), ink);
            marker(g, grip, 7, white, activeColour);
            break;
        }
        case Diagram::route:
        {
            for (int i = 0; i < 5; ++i)
            {
                const auto radius = 4.0f + i * 5;
                g.setColour(i < roundToInt(live * 5) ? activeColour : grid);
                g.drawEllipse(35 - radius, 52 - radius, radius * 2, radius * 2, 2);
            }
            wire(g, {{61, 52}, {179, 52}, {179, 30}, {207, 30}}, ink, true);
            wire(g, {{179, 52}, {179, 74}, {207, 74}}, ink, true);
            wire(g, {{179, 52}, {207, 52}}, ink, true);
            const auto x = 70 + 97 * value;
            marker(g, {x, 52}, 10, activeColour, ink);
            for (int i = 0; i < 3; ++i)
            {
                g.setColour(chip);
                g.fillEllipse(203, 23.0f + i * 22, 53, 14);
                g.setColour(ink);
                g.drawEllipse(203, 23.0f + i * 22, 53, 14, 1);
            }
            break;
        }
        case Diagram::blend:
        {
            const float edge = 235 - value * 190;
            for (int x = 45; x <= 235; x += 4)
            {
                const float amplitude = x < edge ? 24 * std::sin(x * 0.17f) : 14 * std::cos(x * 0.79f);
                stroke(g, {static_cast<float>(x), 49 - amplitude}, {static_cast<float>(x), 49 + amplitude},
                       x < edge ? activeColour : ink, 2);
            }
            const auto liveEdge = 235 - live * 190;
            stroke(g, {liveEdge, 27}, {liveEdge, 71}, grid, 2);
            stroke(g, {edge, 17}, {edge, 83}, ink, 3);
            marker(g, {edge, 83}, 7, activeColour, ink);
            break;
        }
        case Diagram::smear:
        case Diagram::seam:
        {
            const bool diffusion = diagram == Diagram::smear;
            const auto length = 20 + value * 150;
            const auto actual = 20 + live * 150;
            stroke(g, {39, 78}, {241, 78}, grid);
            stroke(g, {55, 78}, {55, 22}, ink, 3);
            stroke(g, {55, 22}, {55 + length, 78}, ink);
            stroke(g, {55 + length, 78}, {55 + length, 27}, grid);
            stroke(g, {55, 78}, {55 + actual, 38}, activeColour);
            marker(g, {55 + length, 78}, 7, white, activeColour);
            if (diffusion)
                for (int i = 1; i < 8; ++i)
                {
                    const auto x = 55 + i * actual / 7.0f;
                    const auto height = (8 - i) * 4.0f;
                    stroke(g, {x, 78}, {x, 78 - height}, activeColour);
                }
            break;
        }
        case Diagram::transposition:
        {
            const auto angle = 0.69f + value * 0.62f;
            const Point<float> c{140, 73};
            arc(g, c, 67, 55, 0.69f, 1.31f, grid);
            for (int i = 0; i < 9; ++i)
                stroke(g, onRing(c, 65, 53, 0.69f + 0.0775f * i),
                          onRing(c, 72, 60, 0.69f + 0.0775f * i), ink);
            stroke(g, c, onRing(c, 67, 55, angle), activeColour, 3);
            marker(g, c, 6, white, ink);
            break;
        }
    }
}

class DiagramControl final : public Component, public SettableTooltipClient
{
public:
    DiagramControl(Processor& owner, const char* parameterId, const char* caption, Diagram kind,
                   unsigned midiMask = 0)
        : p(owner), gesture(owner), id(parameterId), label(caption), diagram(kind), mask(midiMask)
    {
        setTooltip("drag the drawing to adjust " + String(label).toLowerCase());
        setMouseCursor(MouseCursor::LeftRightResizeCursor);
    }

    void paint(Graphics& g) override
    {
        const auto bounds = getLocalBounds();
        box(g, bounds, white, (isMouseOver() || isMouseButtonDown()) ? red : ink);
        if (!isEnabled()) g.setOpacity(0.48f);
        const auto morph = roundToInt(parameter(p, "morph"));
        const bool tail = parameter(p, "patch") > 0;
        auto kind = diagram;
        String title(label);
        auto amount = current();
        auto effective = amount;
        if (diagram == Diagram::bend)
        {
            if (morph == 1) { kind = Diagram::blend; title = "BLEND"; effective = p.shownBlend.load(); }
            else if (morph == 2) { kind = Diagram::smear; title = "SMEAR"; effective = p.shownSmear.load(); }
            else if (tail) { kind = Diagram::route; title = "TAIL > NEXT LAYER"; effective = p.tailColour.load(); }
            else { kind = Diagram::bend; title = "SPECTRUM > POSITION"; effective = std::abs(p.readBend.load()) / 0.11f; }
        }
        else if (diagram == Diagram::blend) effective = p.shownBlend.load();
        else if (diagram == Diagram::smear) effective = p.shownSmear.load();
        else if (diagram == Diagram::seam && parameter(p, "follow") > 0) effective = p.sliceOverlap.load();

        text(g, ink, 12, title, {10, 4, getWidth() - 70, 22}, Justification::centredLeft, true);
        const auto numeric = diagram == Diagram::transposition ? String(parameter(p, id), 1) + " ST"
                            : (diagram == Diagram::seam ? String(parameter(p, id), 0) + " MS"
                                                       : String(roundToInt(amount * 100)) + "%");
        text(g, ink, 11, numeric, {getWidth() - 67, 4, 56, 22}, Justification::centredRight);
        drawDiagram(g, bounds.reduced(8, 0).withTrimmedTop(28).withTrimmedBottom(8), kind, amount, effective);
    }

    void mouseDown(const MouseEvent& e) override
    {
        start = current();
        dragStart = e.position;
        gesture.begin(id, mask);
    }
    void mouseDrag(const MouseEvent& e) override
    {
        const auto delta = e.position - dragStart;
        const auto divisor = e.mods.isShiftDown() ? 660.0f : 165.0f;
        gesture.set(start + (delta.x - delta.y) / divisor);
        repaint();
    }
    void mouseUp(const MouseEvent&) override { gesture.end(); }
    void mouseDoubleClick(const MouseEvent&) override
    {
        gesture.begin(id, mask);
        gesture.set(p.state.getParameter(id)->getDefaultValue());
        gesture.end();
    }

private:
    float current() const { return p.state.getParameter(id)->getValue(); }
    Processor& p;
    ParamGesture gesture;
    const char* id;
    const char* label;
    Diagram diagram;
    unsigned mask;
    float start = 0;
    Point<float> dragStart;
};
} // namespace warpUI

class Editor final : public AudioProcessorEditor, private Timer
{
public:
    explicit Editor(Processor& owner)
        : AudioProcessorEditor(owner), p(owner), stack(owner),
          morphSurface(owner, "link", "PATCH", warpUI::Diagram::bend, 4),
          rateSurface(owner, "rateShift", "PITCH", warpUI::Diagram::transposition, 16),
          seamSurface(owner, "seam", "SPLICE", warpUI::Diagram::seam),
          blendSurface(owner, "blend", "BASE BLEND", warpUI::Diagram::blend),
          smearSurface(owner, "smear", "BASE SMEAR", warpUI::Diagram::smear, 8)
    {
        setLookAndFeel(&look);
        for (auto* component : std::array<Component*, 7>{&stack, &morphSurface, &rateSurface, &seamSurface,
                                                          &blendSurface, &smearSurface, &playButton})
            addAndMakeVisible(component);

        bind(followMode, "follow", {"OFF", "WALK", "SKIP"}, "choose how the reader visits the sixteen sectors");
        bind(align, "align", "keep skips on the host's current sixteenth");
        bind(tailOnly, "printTail", "print the diffusion return on its own");
        bind(printSource, "print", {"MIX", "SPECTRUM", "READER"}, "choose the audio recorded onto the next disc");
        bind(memory, "memory", {"1 BAR", "2 BARS", "4 BARS"}, "choose the duration recalled by keep");
        bind(patch, "patch", {"SPECTRUM > POSITION", "TAIL > NEXT LAYER"}, "choose the control path in the deck");
        bind(morph, "morph", {"PATCH", "BLEND", "SMEAR"}, "swap the picture and destination of the morph gesture");

        addButton(demoButton, "DEMO", demo, "load the demo onto the source disc");
        addButton(captureButton, "CAPTURE", capture, "hold up to four beats of incoming sound");
        addButton(freezeButton, "FREEZE", freeze, "freeze the selected disc into the spectrum ring");
        addButton(keepButton, "KEEP", keep, "replay the recent gesture");
        addButton(printButton, "PRINT", print, "record the selected tap onto the next disc");
        addButton(liveButton, "INPUT", live, "return to live input capture");

        playButton.setTooltip("start or pause locally, or hold the deck while the host is playing");
        playButton.onClick = [this]
        {
            if (p.hasTransport.load()) p.hostHold.store(!p.hostHold.load());
            else p.localPlay.store(!p.localPlay.load());
            refresh();
        };

        setSize(1176, 720);
        refresh();
        startTimerHz(30);
    }

    ~Editor() override { setLookAndFeel(nullptr); }

    void resized() override
    {
        playButton.setBounds(1016, 13, 144, 30);
        stack.setBounds(14, 63, 746, 518);
        demoButton.setBounds(14, 605, 60, 30);
        captureButton.setBounds(80, 605, 83, 30);
        liveButton.setBounds(169, 605, 65, 30);
        freezeButton.setBounds(259, 605, 75, 30);
        printButton.setBounds(359, 605, 86, 30);
        printSource.setBounds(451, 605, 101, 30);
        tailOnly.setBounds(558, 605, 81, 30);
        keepButton.setBounds(789, 605, 90, 30);
        memory.setBounds(886, 605, 112, 30);
        followMode.setBounds(601, 13, 112, 30);
        align.setBounds(719, 13, 83, 30);

        morph.setBounds(789, 109, 110, 30);
        patch.setBounds(906, 109, 243, 30);
        morphSurface.setBounds(789, 156, 360, 185);
        rateSurface.setBounds(789, 357, 176, 97);
        seamSurface.setBounds(973, 357, 176, 97);
        blendSurface.setBounds(789, 463, 176, 98);
        smearSurface.setBounds(973, 463, 176, 98);
    }

    void paint(Graphics& g) override
    {
        using namespace warpUI;
        g.fillAll(desk);
        g.setColour(deskDot);
        for (int y = 55; y < 690; y += 8)
            for (int x = 4; x < getWidth(); x += 8) g.fillRect(x, y, 2, 2);

        text(g, white, 24, "dvd.warp", {14, 7, 134, 43}, Justification::centredLeft, true);
        text(g, soft, 11, "V" + String(JucePlugin_VersionString), {132, 15, 101, 28});
        text(g, white, 11, "FOLLOW", {526, 13, 69, 30});
        const auto transport = p.hasTransport.load() ? "HOST" : "LOCAL";
        const auto status = p.playing.load() ? "PLAY" : "PAUSE";
        text(g, white, 12, String(transport) + " / " + status, {855, 13, 150, 30}, Justification::centredRight);
        g.setColour(rule);
        g.fillRect(0, 52, getWidth(), 1);
        frame(g, {774, 63, 388, 518}, "MORPH", "DRAG THE DRAWING");
        text(g, ink, 10, "TARGET", {789, 88, 110, 19});
        text(g, ink, 10, "PATCH", {906, 88, 231, 19});

        text(g, soft, 10, "SOURCE", {14, 585, 142, 17});
        text(g, soft, 10, "SPECTRUM", {259, 585, 95, 17});
        text(g, soft, 10, "GENERATIONS", {359, 585, 180, 17});
        text(g, soft, 10, "MOTION", {789, 585, 126, 17});
        if ((p.flags.load() & 4) != 0)
        {
            box(g, {359, 644, 280, 8}, window);
            g.setColour(red);
            g.fillRect(360, 645, roundToInt(p.printProgress.load() * 278), 6);
        }

        g.setColour(desk);
        g.fillRect(0, 681, getWidth(), 39);
        g.setColour(rule);
        g.fillRect(0, 681, getWidth(), 1);
        text(g, white, 11, hint(), {14, 685, getWidth() - 28, 29});
    }

private:
    using State = AudioProcessorValueTreeState;

    void bind(ComboBox& box, const String& id, const StringArray& entries, const String& tooltip)
    {
        box.addItemList(entries, 1);
        box.setTooltip(tooltip);
        box.setColour(ComboBox::textColourId, warpUI::ink);
        addAndMakeVisible(box);
        choices.push_back(std::make_unique<State::ComboBoxAttachment>(p.state, id, box));
    }
    void bind(TextButton& button, const String& id, const String& tooltip)
    {
        button.setTooltip(tooltip);
        button.setClickingTogglesState(true);
        addAndMakeVisible(button);
        toggles.push_back(std::make_unique<State::ButtonAttachment>(p.state, id, button));
    }
    void addButton(TextButton& button, const String& title, unsigned command, const String& tooltip)
    {
        button.setButtonText(title);
        button.setTooltip(tooltip);
        button.onClick = [this, command] { p.commands.fetch_or(command); };
        addAndMakeVisible(button);
    }

    String hint()
    {
        for (auto* child = getComponentAt(getMouseXYRelative()); child != nullptr && child != this;
             child = child->getParentComponent())
            if (auto* tip = dynamic_cast<SettableTooltipClient*>(child))
                if (tip->getTooltip().isNotEmpty()) return tip->getTooltip();
        return "select a disc at its left edge and freeze it into spectrum";
    }

    void refresh()
    {
        const auto flags = p.flags.load();
        const bool captured = (flags & 1) != 0;
        const bool host = p.hasTransport.load();
        const bool paused = host ? p.hostHold.load() : !p.localPlay.load();
        playButton.setButtonText(host ? (paused ? "FOLLOW HOST" : "HOLD DECK") : (paused ? "PLAY" : "PAUSE"));
        playButton.setToggleState(!paused && p.playing.load(), dontSendNotification);
        align.setEnabled(followMode.getSelectedId() == 3);
        printSource.setEnabled(!tailOnly.getToggleState() && (flags & 4) == 0);
        tailOnly.setEnabled((flags & 4) == 0);
        captureButton.setEnabled(!captured);
        freezeButton.setEnabled(captured);
        printButton.setEnabled(captured);
        keepButton.setToggleState((flags & 2) != 0, dontSendNotification);
        printButton.setToggleState((flags & 4) != 0, dontSendNotification);
        printButton.setButtonText((flags & 4) != 0 ? "FINISH" : "PRINT");
        blendSurface.setEnabled(morph.getSelectedId() != 2);
        smearSurface.setEnabled(morph.getSelectedId() != 3);
    }

    void timerCallback() override
    {
        refresh();
        stack.tick();
        repaint();
    }

    Processor& p;
    warpUI::Look look;
    warpUI::StackView stack;
    warpUI::DiagramControl morphSurface, rateSurface, seamSurface, blendSurface, smearSurface;
    ComboBox followMode, printSource, memory, patch, morph;
    TextButton align{"ALIGNED"}, tailOnly{"TAIL ONLY"};
    TextButton demoButton, captureButton, freezeButton, keepButton, printButton, liveButton, playButton;
    std::vector<std::unique_ptr<State::ComboBoxAttachment>> choices;
    std::vector<std::unique_ptr<State::ButtonAttachment>> toggles;
};
