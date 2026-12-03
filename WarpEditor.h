// Included by Plugin.cpp after Processor, inside the plugin's private namespace.
namespace warpUI
{
const Colour desk{0xff0000aa}, deskDot{0xff3333cc}, rule{0xff5555ff}, soft{0xffaaaaff};
const Colour facePaper{0xfff9f8ef}, fieldPaper{0xffe9e9df};
const Colour ink{0xff12121a}, white{0xffffffff}, red{0xffaa0000}, window{0xffc0c0c0};
const Colour well{0xffd0d0d0}, chip{0xffe6e6e6}, grey{0xff888888}, grid{0xffb4b4b4};

void text(Graphics& g, Colour colour, float height, const String& value, Rectangle<int> bounds,
          Justification align = Justification::centredLeft, bool title = false)
{
    g.setColour(colour);
    g.setFont(FontOptions(Font::getDefaultMonospacedFontName(), height, title ? Font::bold : Font::plain));
    g.drawText(value, bounds, align, true);
}

void box(Graphics& g, Rectangle<int> area, Colour fill, Colour border = ink)
{
    g.setColour(fill);
    g.fillRect(area);
    g.setColour(border);
    g.drawRect(area, 1);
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
    }

    Font getComboBoxFont(ComboBox&) override { return mono(); }
    Font getPopupMenuFont() override { return mono(); }

    void drawButtonBackground(Graphics& g, Button& button, const Colour&, bool over, bool down) override
    {
        auto b = button.getLocalBounds();
        const bool active = button.getToggleState() || down;
        box(g, b, active ? red : (over ? white : fieldPaper), over || button.hasKeyboardFocus(true) ? red : ink);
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
        setTooltip("drag the disc to move the reader; select a disc at its left edge or solo a print with S");
    }

    void tick()
    {
        const auto freeze = p.freezeEvent.load();
        const auto tail = p.tailEvent.load();
        freezeFlash = freeze != lastFreeze ? 8 : std::max(0, freezeFlash - 1);
        tailFlash = tail != lastTail ? 8 : std::max(0, tailFlash - 1);
        lastFreeze = freeze;
        lastTail = tail;
        repaint();
    }

    void paint(Graphics& g) override
    {
        const auto flags = p.flags.load();
        const bool captured = (flags & 1) != 0;
        const int prints = captured ? flags >> 3 : 0;
        const bool running = p.playing.load();
        const bool hasSpectrum = captured && p.frozenSpectrum.load();
        const bool tailPatch = parameter(p, "patch") > 0;
        const bool patchActive = parameter(p, "morph") < 0.5f;
        const int selected = std::clamp(p.freezeLayer.load(), 0, prints);
        const int active = std::clamp(p.shownLayer.load(), 0, prints);
        const auto centre = discCentre(active);
        const auto base = onRing(centre, 218, 62, p.basePosition.load());
        const auto read = onRing(centre, 218, 62, p.readPosition.load());
        const Point<float> blend{768, 427}, tail{950, 480};
        const auto solidPort = [&g](Point<float> pt) { marker(g, pt, 4, facePaper, ink); };

        for (int row = 3; row >= 0; --row)
        {
            const bool available = row == 0 || row <= prints;
            drawDisc(g, row, available);
            const auto c = discCentre(row);
            const auto y = roundToInt(c.y + 44);
            const auto colour = available ? ink : grey;
            wire(g, {{38, static_cast<float>(y)}, {138, static_cast<float>(y)}, {156, y - 10.0f}}, colour, false);
            text(g, selected == row && captured ? red : colour, 12,
                 row == 0 ? String("SOURCE") : "PRINT " + String(row), {38, y - 20, 67, 19});
            const Point<float> port{619, c.y + 8};
            wire(g, {{591, c.y + 8}, port, {619, 479}}, grey, true);
            solidPort(port);
            text(g, grey, 9, String(row).paddedLeft('0', 2), {629, roundToInt(port.y) - 13, 30, 17});
        }

        if (captured)
        {
            const auto port = Point<float>{619, centre.y + 8};
            wire(g, {port, {662, port.y}, {662, 402}, {700, 402}}, ink, false);
            const auto colour = running ? red : grey;
            if (parameter(p, "follow") > 0)
            {
                const auto slice = p.shownSlice.load();
                arc(g, centre, 216, 63, (slice + 0.04f) / 16, (slice + 0.94f) / 16, colour);
            }
            stroke(g, base, read, colour);
            marker(g, base, 4, facePaper, colour);
            stroke(g, read, {port.x, read.y}, colour, 1);
            marker(g, read, 5, colour, ink);
            if ((flags & 4) != 0)
            {
                const auto pending = discCentre(std::min(3, prints + 1));
                arc(g, pending, 221, 65, 0, p.printProgress.load(), red);
                const auto tap = p.printTap.load();
                const Point<float> from = tap == 1 ? Point<float>{786, 312}
                    : tap == 2 ? port : tap == 3 ? tail : Point<float>{1142, 427};
                wire(g, {from, {634, from.y}, {634, pending.y + 42}, {568, pending.y + 42}}, red, true);
            }
        }

        wire(g, {{786, 392}, {786, 368}, {821, 368}, {821, 360}}, ink, false);
        wire(g, {{813, 427}, {1227, 427}}, ink, false);
        wire(g, {{861, 427}, {861, 480}, {1075, 480}, {1075, 427}}, ink, false);
        wire(g, {{1142, 427}, {1142, 524}, {1073, 524}, {1073, 537}}, ink, false);
        wire(g, {tail, {950, 507}, {619, 507}, {619, centre.y + 8}},
             tailFlash > 0 ? red : grey, true);
        if (!tailPatch && patchActive)
        {
            const auto signal = hasSpectrum || freezeFlash > 0 ? red : grey;
            wire(g, {{618, 311}, {700, 311}, {700, 265}, {755, 265}}, signal, true);
            wire(g, {{907, 231}, {940, 231}, {940, 267}, {966, 267}}, signal, true);
        }
        wire(g, {{1222, 258}, {1233, 258}, {1233, 537}}, patchActive ? red : grey, true);
        for (const float x : {861.0f, 1075.0f, 1142.0f, 1227.0f}) solidPort({x, 427});
        text(g, ink, 11, "OUT", {1198, 390, 35, 18}, Justification::centredRight);
        text(g, grey, 10, "TAIL > NEXT LAYER", {724, 505, 145, 17});

        drawSpectrum(g, hasSpectrum, running);
        if (!tailPatch && patchActive)
        {
            marker(g, {755, 265}, 4, facePaper, red);
            marker(g, {907, 231}, 4, facePaper, red);
        }
        Path gate;
        gate.startNewSubPath(700, 391);
        gate.lineTo(773, 397);
        gate.lineTo(812, 414);
        gate.lineTo(812, 442);
        gate.lineTo(773, 456);
        gate.lineTo(700, 459);
        gate.closeSubPath();
        g.setColour(facePaper);
        g.fillPath(gate);
        g.setColour(ink);
        g.strokePath(gate, PathStrokeType(1.4f));
        for (int i = 0; i < 7; ++i)
            stroke(g, {705, 399.0f + i * 8}, {769, 412.0f + i * 4}, ink, 1);
        marker(g, blend, 5, facePaper, red);
        text(g, ink, 11, "BLEND " + String(roundToInt(p.shownBlend.load() * 100)) + "%", {715, 462, 117, 18});
        drawTail(g);
    }

    void mouseDown(const MouseEvent& e) override
    {
        if (spectrumBounds().contains(e.getPosition()) && (p.flags.load() & 1) != 0)
        {
            p.commands.fetch_or(freeze);
            return;
        }
        if (e.x < 138 && e.y >= 250 && e.y < 537)
        {
            const int row = std::clamp(roundToInt((e.y - 270.0f) / 80.0f), 0, 3);
            const auto stateFlags = p.flags.load();
            if ((stateFlags & 1) != 0 && row <= stateFlags >> 3) p.freezeLayer.store(row);
            repaint();
            return;
        }
        if (e.x >= 143 && e.x <= 595 && e.y >= 162 && e.y < 537)
        {
            dragging = true;
            gesture.begin("x", 1);
            mouseDrag(e);
        }
    }

    void mouseDrag(const MouseEvent& e) override
    {
        if (!dragging) return;
        if (parameter(p, "follow") > 0)
            gesture.set((e.position.x - 143) / 452);
        else
        {
            const auto centre = discCentre(std::clamp(p.soloLayer.load(), 0, 3));
            const auto dx = (e.position.x - centre.x) / 224;
            const auto dy = (e.position.y - centre.y) / 69;
            if (std::abs(dx) + std::abs(dy) < 0.025f) return;
            const auto angle = std::atan2(dy, dx) / tau + 0.25f;
            const auto phase = angle - std::floor(angle);
            gesture.set(phase);
            p.manualPosition.store(phase);
        }
        repaint();
    }

    void mouseUp(const MouseEvent&) override { dragging = false; gesture.end(); }

private:
    static Point<float> discCentre(int row) { return {369, 231.0f + 80.0f * row}; }
    static Rectangle<int> spectrumBounds() { return {755, 214, 152, 100}; }

    void drawDisc(Graphics& g, int row, bool available)
    {
        const auto centre = discCentre(row);
        const auto sprite = available ? (row == 3 ? 2 : row) : 3;
        const int y = roundToInt(centre.y) - 69;
        const int height = std::min(154, getHeight() - y);
        if (height <= 0) return;
        g.setImageResamplingQuality(Graphics::lowResamplingQuality);
        g.drawImage(discs, 143, y, 452, height, 0, sprite * 154, 452, height);
        if (!available || row == 0) return;
        for (int sector = 0; sector < 16; ++sector)
        {
            const auto bend = p.discBends[static_cast<size_t>(row - 1)][static_cast<size_t>(sector)].load();
            if (std::abs(bend) < 0.0007f) continue;
            const auto phase = sector / 16.0f;
            arc(g, centre, 198, 60, phase, phase + std::clamp(bend, -0.035f, 0.035f), grey);
        }
    }

    Image discs = ImageCache::getFromMemory(BinaryData::discs_png, BinaryData::discs_pngSize);

    void drawSpectrum(Graphics& g, bool ready, bool running)
    {
        const auto frame = spectrumBounds();
        const auto screen = frame.reduced(7);
        box(g, frame, chip);
        g.setColour(ink);
        g.fillRect(screen);
        for (int y = screen.getY() + 13; y < screen.getBottom(); y += 14)
            stroke(g, {static_cast<float>(screen.getX()), static_cast<float>(y)},
                      {static_cast<float>(screen.getRight()), static_cast<float>(y)}, grey.withAlpha(0.35f), 1);
        for (int x = screen.getX() + 10; x < screen.getRight(); x += 13)
            stroke(g, {static_cast<float>(x), static_cast<float>(screen.getY())},
                      {static_cast<float>(x), static_cast<float>(screen.getBottom())}, grey.withAlpha(0.25f), 1);
        Path envelope;
        for (int i = 0; i < 24; ++i)
        {
            const auto x = screen.getX() + 3 + i * (screen.getWidth() - 6) / 24.0f;
            const auto bottom = screen.getBottom() - 4.0f;
            const auto bin = ready ? jlimit(0.0f, 1.0f, p.spectrumBins[static_cast<size_t>(i)].load()) : 0.0f;
            const auto y = bottom - bin * (screen.getHeight() - 12);
            for (int pixel = roundToInt(bottom); pixel >= roundToInt(y); pixel -= 3)
            {
                g.setColour(chip);
                g.fillRect(roundToInt(x), pixel, 2, 1);
            }
            if (i == 0) envelope.startNewSubPath(x, y);
            else { envelope.lineTo(x, envelope.getCurrentPosition().y); envelope.lineTo(x, y); }
        }
        if (ready)
        {
            g.setColour((running || freezeFlash > 0) ? Colour{0xffed332e} : grey);
            g.strokePath(envelope, PathStrokeType(1.4f));
        }
        const int origin = p.freezeOrigin.load();
        text(g, ready ? ink : grey, 11, ready ? (origin < 0 ? String("HELD")
             : origin == 0 ? String("FROM SOURCE") : "FROM P" + String(origin)) : String("NO SPECTRUM"),
             {853, 326, 102, 32});
        text(g, ink, 11, "FREEZE", {755, 180, 152, 24}, Justification::centred);
    }

    void drawTail(Graphics& g)
    {
        const auto smear = p.shownSmear.load();
        const auto colour = p.tailColour.load();
        const bool active = p.playing.load() && p.tailSignal.load();
        for (int i = 0; i < 9; ++i)
        {
            const auto radius = (17.0f - i * 1.15f) * (0.65f + smear * 0.65f);
            const auto x = 876.0f + i * 18.0f;
            g.setColour(active && i < roundToInt(9 * colour) ? red : ink);
            g.drawEllipse(x - radius, 480 - radius * 1.35f, radius * 2, radius * 2.7f, 1.2f);
        }
        text(g, ink, 10, "SMEAR " + String(roundToInt(smear * 100)) + "%", {901, 513, 139, 16});
    }

    Processor& p;
    ParamGesture gesture;
    bool dragging = false;
    unsigned lastFreeze = 0, lastTail = 0;
    int freezeFlash = 0, tailFlash = 0;
};

enum class Diagram { bend, route, blend, smear, seam, transposition, position, speed };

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
        case Diagram::position:
        case Diagram::speed:
        {
            stroke(g, {21, 54}, {260, 54}, ink, 3);
            for (int tick = 0; tick <= 8; ++tick)
            {
                const auto x = 21 + tick * (239.0f / 8);
                stroke(g, {x, 43}, {x, 66}, grey, 2);
            }
            marker(g, {21 + value * 239, 54}, 8, white, ink);
            marker(g, {21 + live * 239, 54}, 5, red, ink);
            break;
        }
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
        if (diagram != Diagram::bend && (isMouseOver() || isMouseButtonDown()))
            box(g, bounds, facePaper, red);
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

        const bool reading = p.playing.load() && !isMouseButtonDown();
        if (reading && diagram == Diagram::bend) amount = p.shownLink.load();
        if (reading && diagram == Diagram::transposition) amount = (p.shownRate.load() + 24) / 48;
        if (diagram == Diagram::position) effective = p.readPosition.load();
        if (diagram == Diagram::speed) effective = 0.5f + p.readSpeed.load() / 4.0f;
        const auto numeric = diagram == Diagram::position ? String(roundToInt((reading ? effective : amount) * 100)) + "%"
                            : diagram == Diagram::speed ? String(reading ? p.readSpeed.load() : (amount - 0.5f) * 4, 2) + "x"
                            : diagram == Diagram::transposition ? String(amount * 48 - 24, 1) + " ST"
                            : (diagram == Diagram::seam ? String(parameter(p, id), 0) + " MS"
                                                       : String(roundToInt(amount * 100)) + "%");
        if (diagram == Diagram::bend)
        {
            const int bottom = getHeight() - 39;
            Path bezel;
            bezel.startNewSubPath(1, 1);
            bezel.lineTo(getWidth() - 15.0f, 1);
            bezel.lineTo(getWidth() - 1.0f, 15);
            bezel.lineTo(getWidth() - 1.0f, bottom - 14.0f);
            bezel.lineTo(getWidth() - 15.0f, static_cast<float>(bottom));
            bezel.lineTo(1, static_cast<float>(bottom));
            bezel.closeSubPath();
            g.setColour(facePaper);
            g.fillPath(bezel);
            g.setColour(ink);
            g.strokePath(bezel, PathStrokeType(1.4f));
            g.setColour(grid);
            for (int y = 13; y < bottom - 5; y += 12)
                for (int x = 13; x < getWidth() - 11; x += 12)
                    g.fillRect(x, y, 1, 1);
            if (kind == Diagram::bend)
            {
                const auto x = 20 + 212 * jlimit(0.0f, 1.0f, amount);
                const auto y = 111 - 90 * jlimit(0.0f, 1.0f, parameter(p, "y"));
                wire(g, {{15, 69}, {245, 69}}, grey, true);
                const Point<float> start{52, 87}, control{82, 77}, head{x, y};
                stroke(g, start, control, red, 1);
                stroke(g, control, head, red, 1);
                marker(g, start, 4, facePaper, red);
                marker(g, control, 4, facePaper, red);
                marker(g, head, 6, red, ink);
            }
            else drawDiagram(g, {9, 8, getWidth() - 18, bottom - 14}, kind, amount, effective);
            text(g, ink, 11, "X " + numeric + "  /  Y RATE " + String(p.readSpeed.load(), 2) + "x",
                 {2, bottom + 2, getWidth() - 4, 17});
            text(g, grey, 10, (p.flags.load() & 2) != 0 ? "TRACE / LOOP PLAYING" : "TRACE / LIVE",
                 {2, bottom + 19, getWidth() - 4, 16});
        }
        else if (bounds.getHeight() < 30)
        {
            text(g, ink, 11, title, {0, 0, 91, getHeight()});
            if (getWidth() > 200)
            {
                text(g, ink, 11, numeric, {94, 0, 75, getHeight()}, Justification::centredRight);
                drawDiagram(g, {184, 3, getWidth() - 188, getHeight() - 6}, kind, amount, effective);
            }
            else
                text(g, grey, 10, numeric, {getWidth() - 29, 0, 29, getHeight()}, Justification::centredRight);
        }
        else
        {
            const auto compact = bounds.getHeight() < 60;
            text(g, ink, compact ? 9 : 12, title, {7, 2, getWidth() - 45, 20});
            text(g, ink, compact ? 9 : 11, numeric, {getWidth() - 43, 2, 36, 20}, Justification::centredRight);
            drawDiagram(g, bounds.reduced(7, 0).withTrimmedTop(compact ? 19 : 26).withTrimmedBottom(4),
                        kind, amount, effective);
        }
        if (!isEnabled())
        {
            g.setColour(white.withAlpha(0.55f));
            g.fillRect(bounds.reduced(1));
        }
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
class SignalDisplay
{
public:
    void tick(Processor& p)
    {
        const auto read = p.monitorQueue.read(p.monitorQueue.getNumReady());
        if (read.blockSize1 + read.blockSize2 == 0) return;
        const auto last = read.blockSize2 != 0 ? read.startIndex2 + read.blockSize2 - 1
                                              : read.startIndex1 + read.blockSize1 - 1;
        const auto& frame = p.monitorFrames[static_cast<size_t>(last)];
        for (auto& peak : peaks) peak *= 0.88f;
        const auto measure = [&](int start, int count)
        {
            for (int i = start; i < start + count; ++i)
                for (const auto& pair : p.monitorFrames[static_cast<size_t>(i)].output)
                {
                    peaks[0] = std::max(peaks[0], std::abs(pair.l));
                    peaks[1] = std::max(peaks[1], std::abs(pair.r));
                }
        };
        measure(read.startIndex1, read.blockSize1);
        measure(read.startIndex2, read.blockSize2);
        output = frame.output;
        for (size_t i = 0; i < frame.input.size(); ++i)
        {
            const auto input = frame.input[i];
            const auto signal = frame.output[i];
            const auto windowGain = 0.5f - 0.5f * std::cos(tau * static_cast<float>(i) / MonitorFrame::size);
            inputTrace[i] = input;
            spectrum[i] = 0.5f * (signal.l + signal.r) * windowGain;
            difference[i] = spectrum[i] - 0.5f * (input.l + input.r) * windowGain;
        }
        fft.performFrequencyOnlyForwardTransform(spectrum.data(), true);
        fft.performFrequencyOnlyForwardTransform(difference.data(), true);
        for (int row = 0; row < bands; ++row)
        {
            const auto logBin = [](int band)
            {
                return roundToInt(std::pow(MonitorFrame::size / 2.0f, static_cast<float>(band) / bands));
            };
            const auto first = logBin(row);
            const auto lastBin = std::max(first + 1, logBin(row + 1));
            const auto intensity = [&](const auto& values)
            {
                const auto peak = *std::max_element(values.begin() + first, values.begin() + lastBin);
                const auto db = Decibels::gainToDecibels(4.0f * peak / MonitorFrame::size, -65.0f);
                return jlimit(0.0f, 1.0f, (db + 65) / 58);
            };
            const auto level = intensity(spectrum);
            const auto delta = intensity(difference);
            const auto heat = jlimit(0.0f, 1.0f, (delta - 0.15f) * 1.25f);
            const auto signal = ink.interpolatedWith(chip, level);
            const auto changed = ink.interpolatedWith(Colour{0xffff3c27}, delta);
            waterfall.setPixelAt(column, bands - 1 - row, signal.interpolatedWith(changed, heat));
        }
        column = (column + 1) % history;
    }

    void paintInput(Graphics& g, Rectangle<int> area, bool captured) const
    {
        box(g, area, facePaper, facePaper);
        for (int i = 1; i < 8; ++i)
        {
            const auto x = area.getX() + i * area.getWidth() / 8;
            g.setColour(grid);
            for (int y = area.getY() + 4; y < area.getBottom() - 3; y += 5) g.fillRect(x, y, 1, 1);
        }
        const auto width = static_cast<size_t>(area.getWidth());
        for (int x = 1; x < area.getWidth() - 1; ++x)
        {
            const auto first = static_cast<size_t>(x - 1) * inputTrace.size() / width;
            const auto end = static_cast<size_t>(x) * inputTrace.size() / width;
            float lo = 0, hi = 0;
            for (auto i = first; i < end; ++i)
            {
                lo = std::min({lo, inputTrace[i].l, inputTrace[i].r});
                hi = std::max({hi, inputTrace[i].l, inputTrace[i].r});
            }
            const auto range = (area.getHeight() - 6) * 0.48f;
            const auto at = static_cast<float>(area.getX() + x);
            stroke(g, {at, area.getCentreY() - jmin(1.0f, hi * 2) * range},
                      {at, area.getCentreY() - jmax(-1.0f, lo * 2) * range + 1}, captured ? grey : ink, 1);
        }
        g.setColour(captured ? grey : red);
        g.fillRect(area.getRight() - 3, area.getY() + 5, 1, area.getHeight() - 10);
    }

    void paintOut(Graphics& g, Rectangle<int> area) const
    {
        auto body = area.withTrimmedBottom(19);
        auto meters = body.removeFromRight(23);
        body.removeFromRight(8);
        auto scope = body.removeFromRight(75);
        auto spectral = body.withTrimmedRight(8);
        box(g, spectral, ink);
        g.setImageResamplingQuality(Graphics::lowResamplingQuality);
        const auto first = (history - column) * spectral.getWidth() / history;
        g.drawImage(waterfall, spectral.getX(), spectral.getY(), first, spectral.getHeight(),
                    column, 0, history - column, bands);
        if (column != 0)
            g.drawImage(waterfall, spectral.getX() + first, spectral.getY(), spectral.getWidth() - first,
                        spectral.getHeight(), 0, 0, column, bands);
        g.setColour(white.withAlpha(0.16f));
        for (int y = spectral.getY() + 13; y < spectral.getBottom(); y += 14)
            g.fillRect(spectral.getX(), y, spectral.getWidth(), 1);
        box(g, scope, ink);
        const auto c = scope.getCentre().toFloat();
        const auto r = 0.43f * std::min(scope.getWidth(), scope.getHeight());
        g.setColour(grey.withAlpha(0.75f));
        g.drawEllipse(c.x - r, c.y - r, 2 * r, 2 * r, 1);
        stroke(g, {c.x - r, c.y}, {c.x + r, c.y}, grey, 1);
        stroke(g, {c.x, c.y - r}, {c.x, c.y + r}, grey, 1);
        for (size_t i = 0; i < output.size(); i += 2)
        {
            const auto sample = output[i];
            const auto side = jlimit(-1.0f, 1.0f, 1.6f * (sample.l - sample.r));
            const auto mid = jlimit(-1.0f, 1.0f, 1.6f * (sample.l + sample.r));
            g.setColour(i < output.size() / 2 ? chip : Colour{0xffff3c27});
            g.fillRect(roundToInt(c.x + r * side), roundToInt(c.y - r * mid), 2, 1);
        }
        for (int channel = 0; channel < 2; ++channel)
        {
            const auto db = Decibels::gainToDecibels(peaks[static_cast<size_t>(channel)], -48.0f);
            const auto active = jlimit(0, 16, roundToInt((db + 48) / 3));
            for (int segment = 0; segment < 16; ++segment)
            {
                g.setColour(segment >= active ? grid : (segment >= 13 ? red : ink));
                g.fillRect(meters.getX() + 4 + 10 * channel, meters.getBottom() - 4 -
                           segment * (meters.getHeight() - 4) / 16, 5, 3);
            }
        }
        const auto label = [y = area.getBottom() - 16, &g](Rectangle<int> rct, const String& title)
        {
            text(g, grey, 10, title, {rct.getX(), y, rct.getWidth(), 16});
        };
        label(spectral, "SPECTRAL HISTORY");
        text(g, red, 10, "OUT - IN", spectral.withY(area.getBottom() - 16).withHeight(16),
             Justification::centredRight);
        label(scope, "STEREO");
        label(meters, "L R");
    }

private:
    static constexpr int history = 192, bands = 24;
    Image waterfall{Image::RGB, history, bands, true};
    int column = 0;
    dsp::FFT fft{MonitorFrame::fftOrder};
    std::array<float, MonitorFrame::size * 2> spectrum {}, difference {};
    std::array<Stereo, MonitorFrame::size> inputTrace {}, output {};
    std::array<float, 2> peaks {};
};

void drawMotion(Graphics& g, Rectangle<int> area, const MotionTrace& trace, int bars, bool running)
{
    static constexpr std::array<const char*, 5> labels {"POSITION", "RATE", "PITCH", "SMEAR", "MORPH"};
    auto legend = area.removeFromLeft(175);
    const auto left = area.getX();
    const auto laneHeight = area.getHeight() / static_cast<int>(labels.size());
    const auto width = static_cast<float>(area.getWidth() - 1);
    const auto loopStart = trace.kept ? left : roundToInt(area.getRight() - width * bars / 4.0f);
    g.setColour(red.withAlpha(0.065f));
    g.fillRect(area.withLeft(loopStart));
    for (int tick = 0; tick <= 16; ++tick)
    {
        const auto x = left + width * tick / 16.0f;
        stroke(g, {x, static_cast<float>(area.getY())}, {x, static_cast<float>(area.getBottom())},
               tick % 4 == 0 ? grey : grid, 1);
    }
    for (size_t lane = 0; lane < labels.size(); ++lane)
    {
        const auto y = area.getY() + static_cast<int>(lane) * laneHeight;
        text(g, ink, 11, labels[lane], {legend.getX(), y, legend.getWidth(), laneHeight});
        g.setColour(grid);
        g.fillRect(left, y + laneHeight - 1, area.getWidth(), 1);
        Path path;
        for (int i = trace.first; i < tracePoints; ++i)
        {
            const auto& m = trace.points[static_cast<size_t>(i)];
            const std::array<float, 5> values {m.x, m.y, (m.rateShift + 24) / 48, m.smear, m.link};
            const auto x = left + width * i / (tracePoints - 1);
            const auto at = y + 3 + (1 - values[lane]) * (laneHeight - 6);
            if (i == trace.first) path.startNewSubPath(x, at);
            else { path.lineTo(x, path.getCurrentPosition().y); path.lineTo(x, at); }
        }
        g.setColour(lane == 4 ? red : ink);
        g.strokePath(path, PathStrokeType(lane == 4 ? 1.7f : 1.0f));
    }
    g.setColour(red);
    g.drawRect(area.withLeft(loopStart), 1);
    if (trace.kept)
    {
        const auto x = left + trace.cursor * width;
        const auto y = static_cast<float>(area.getY());
        const auto colour = running ? red : grey;
        stroke(g, {x, y}, {x, static_cast<float>(area.getBottom())}, colour);
        marker(g, {x, y + 3}, 4, colour, ink);
    }
}
} // namespace warpUI

class Editor final : public AudioProcessorEditor, private Timer
{
public:
    explicit Editor(Processor& owner)
        : AudioProcessorEditor(owner), p(owner), stack(owner),
          morphSurface(owner, "link", "PATCH", warpUI::Diagram::bend, 4),
          positionSurface(owner, "x", "POSITION", warpUI::Diagram::position, 1),
          speedSurface(owner, "y", "RATE", warpUI::Diagram::speed, 2),
          rateSurface(owner, "rateShift", "PITCH", warpUI::Diagram::transposition, 16),
          seamSurface(owner, "seam", "SPLICE", warpUI::Diagram::seam),
          blendSurface(owner, "blend", "BASE BLEND", warpUI::Diagram::blend),
          smearSurface(owner, "smear", "BASE SMEAR", warpUI::Diagram::smear, 8)
    {
        setLookAndFeel(&look);
        for (auto* component : std::array<Component*, 10>{&stack, &morphSurface, &positionSurface, &speedSurface,
                  &rateSurface, &seamSurface, &blendSurface, &smearSurface, &playButton, &stopButton})
            addAndMakeVisible(component);

        strip(followMode, "follow", {"OFF", "WALK", "SKIP"}, "choose how the reader visits the sixteen sectors");
        strip(morph, "morph", {"PATCH", "BLEND", "SMEAR"}, "swap the drawing and destination of the morph gesture");
        strip(memory, "memory", {"1 BAR", "2 BARS", "4 BARS"}, "choose the duration recalled by keep");
        strip(printSource, "print", {"MIX", "SPEC", "READ"}, "choose the audio recorded onto the next disc", "printTail");
        bind(patch, "patch", {"SPECTRUM > POSITION", "TAIL > NEXT LAYER"}, "choose the control path in the deck");
        bind(align, "align", "keep skips on the host's current sixteenth");
        bind(tailOnly, "printTail", "print the diffusion return on its own");
        for (size_t i = 0; i < solos.size(); ++i)
        {
            auto& button = solos[i];
            button.setButtonText("S");
            button.setTooltip("solo print " + String(i + 1));
            button.onClick = [this, row = static_cast<int>(i + 1)]
            {
                p.soloLayer.store(p.soloLayer.load() == row ? 0 : row);
                refresh();
            };
            addAndMakeVisible(button);
        }
        addButton(demoButton, "DEMO", demo, "load the demo onto the source disc");
        addButton(captureButton, "CAPTURE", capture, "hold up to four beats of incoming sound");
        addButton(freezeButton, "FREEZE", freeze, "freeze the selected disc into the spectrum");
        addButton(printButton, "PRINT", print, "record the selected tap onto the next disc");
        addButton(liveButton, "BACK TO INPUT", live, "return to live input capture");

        addAndMakeVisible(keepButton);
        keepButton.setTooltip("save and loop the most recent movement");
        keepButton.onClick = [this] { if ((p.flags.load() & 2) == 0) p.commands.fetch_or(keep); };
        stopButton.setButtonText("STOP REPLAY");
        stopButton.setTooltip("release the saved motion loop");
        stopButton.onClick = [this] { if ((p.flags.load() & 2) != 0) p.commands.fetch_or(keep); };
        playButton.setTooltip("start or pause locally, or hold the deck while the host is playing");
        playButton.onClick = [this]
        {
            if (p.hasTransport.load()) p.hostHold.store(!p.hostHold.load());
            else p.localPlay.store(!p.localPlay.load());
            refresh();
        };

        setSize(1280, 1006);
        p.monitorOpen.store(true);
        refresh();
        startTimerHz(30);
    }

    ~Editor() override
    {
        stopTimer();
        p.monitorOpen.store(false);
        setLookAndFeel(nullptr);
    }

    void resized() override
    {
        stack.setBounds(0, 0, 1280, 537);
        for (int i = 0; i < 3; ++i)
            solos[static_cast<size_t>(i)].setBounds(106, 338 + i * 80, 25, 24);

        followMode[0].setBounds(36, 130, 52, 33);
        followMode[1].setBounds(97, 130, 63, 33);
        followMode[2].setBounds(179, 130, 73, 33);
        align.setBounds(262, 130, 71, 33);
        layOut(morph, {965, 130, 255, 33});
        patch.setBounds(965, 171, 255, 25);
        morphSurface.setBounds(965, 222, 259, 171);
        blendSurface.setBounds(965, 394, 119, 26);
        smearSurface.setBounds(1090, 394, 113, 26);
        freezeButton.setBounds(754, 328, 90, 33);

        const auto reader = stationBody(0);
        const std::array<warpUI::DiagramControl*, 4> lanes {&positionSurface, &speedSurface, &rateSurface, &seamSurface};
        for (int i = 0; i < 4; ++i)
            lanes[static_cast<size_t>(i)]->setBounds(reader.getX(), reader.getY() + 1 + i * 26, reader.getWidth(), 24);
        const auto input = stationBody(1);
        captureButton.setBounds(input.withHeight(33).withBottomY(input.getBottom()));
        const auto write = stationBody(2);
        layOut(printSource, {write.getX(), write.getY() + 41, write.getWidth() - 46, 31});
        tailOnly.setBounds(write.getRight() - 43, write.getY() + 41, 43, 31);
        printButton.setBounds(write.withHeight(33).withBottomY(write.getBottom()));

        layOut(memory, {1011, 778, 226, 35});
        keepButton.setBounds(1011, 821, 226, 34);
        stopButton.setBounds(1011, 866, 226, 34);
        demoButton.setBounds(37, 956, 61, 32);
        liveButton.setBounds(116, 956, 140, 32);
        playButton.setBounds(1083, 956, 128, 32);
    }

    void paint(Graphics& g) override
    {
        using namespace warpUI;
        g.fillAll(desk);
        g.setColour(ink);
        g.fillRect(24, 93, 1235, 624);
        box(g, {16, 86, 1235, 625}, fieldPaper);
        g.setColour(Colour{0xffb7b6ac});
        for (int y = 104; y < 537; y += 16)
            for (int x = 25; x < 1241; x += 16) g.fillRect(x, y, 2, 2);
        text(g, white, 29, "dvd.warp", {24, 9, 157, 43}, Justification::centredLeft, true);
        text(g, white, 12, "PIXEL DECK", {192, 22, 126, 28});
        text(g, white, 11, "V" + String(JucePlugin_VersionString), {1120, 21, 131, 28}, Justification::centredRight);
        text(g, grey, 11, "FOLLOW", {38, 101, 100, 19});
        text(g, ink, 12, "MORPH FIELD", {965, 101, 170, 19});
        stroke(g, {706, 123}, {743, 123}, ink, 1);
        wire(g, {{706, 150}, {743, 150}}, red, true);
        text(g, grey, 10, "AUDIO", {752, 115, 64, 15});
        text(g, grey, 10, "CONTROL", {752, 142, 70, 15});

        const auto captured = (p.flags.load() & 1) != 0;
        const auto row = p.shownLayer.load();
        const auto disc = row == 0 ? String("SOURCE") : "P" + String(row);
        const auto step = String(p.shownSlice.load() + 1).paddedLeft('0', 2);
        const auto mode = roundToInt(parameter(p, "follow"));
        const auto prefix = mode == 1 ? "WALK   " : mode == 2 ? "SKIP   " : "";
        const auto readout = captured ? prefix + disc + "   " + (parameter(p, "follow") > 0 ? "STEP " : "SECTOR ")
            + step + " / 16" : String("READY FOR INPUT");
        box(g, {360, 130, 290, 33}, facePaper);
        text(g, ink, 12, readout, {372, 130, 266, 33});

        static constexpr std::array<const char*, 4> names {"READER", "INPUT / 4 BEATS", "WRITE HEAD", "OUT / SIGNAL TRACE"};
        for (int i = 0; i < 4; ++i) panel(g, station(i), names[static_cast<size_t>(i)]);
        const auto input = stationBody(1);
        signals.paintInput(g, input.withTrimmedBottom(40), captured);
        auto write = stationBody(2).withHeight(33);
        const bool printing = (p.flags.load() & 4) != 0;

        if (printing)
        {
            g.setColour(red.withAlpha(0.25f));
            g.fillRect(write.reduced(1).withWidth(roundToInt((write.getWidth() - 2) * p.printProgress.load())));
        }
        for (int i = 0; i < 4; ++i)
            stroke(g, {static_cast<float>(write.getX() + 10 + i * 4), static_cast<float>(write.getY() + 21)},
                      {static_cast<float>(write.getX() + 17 + i * 4), static_cast<float>(write.getY() + 11)},
                      printing ? red : ink, 1);
        text(g, ink, 11, printing ? "WRITING  " + String(roundToInt(p.printProgress.load() * 100)) + "%"
                                 : String("PRINT TAP"), write.withTrimmedLeft(38));
        signals.paintOut(g, stationBody(3));

        g.setColour(ink);
        g.fillRect(24, 733, 1234, 216);
        panel(g, {16, 725, 1235, 218}, "MOTION BUFFER", motionTrace.kept
              ? (p.playing.load() ? "LOOP PLAYING" : "LOOP HELD") : "BUFFER LIVE");
        drawMotion(g, {35, 786, 940, 126}, motionTrace, 1 << roundToInt(parameter(p, "memory")), p.playing.load());
        text(g, grey, 10, "LOOP LENGTH", {1011, 756, 178, 20});
        text(g, red, 11, "KEEP LOOP / " + memory[static_cast<size_t>(
                      roundToInt(parameter(p, "memory")))].getButtonText(), {582, 751, 377, 23},
             Justification::centred);
        text(g, grey, 10, "TAKE OVER PER LANE", {1011, 902, 220, 22});
        for (int i = 0; i <= 4; ++i)
            text(g, grey, 10, String(i - 4), {207 + i * 190, 913, 29, 19});
        text(g, white, 11, hint(), {270, 956, 800, 32});
        text(g, white, 11, p.hasTransport.load() ? "HOST" : "LOCAL", {1213, 956, 38, 32},
             Justification::centredRight);
    }

private:
    using State = AudioProcessorValueTreeState;

    static Rectangle<int> station(int index)
    {
        static constexpr std::array<int, 4> starts {36, 388, 636, 868};
        static constexpr std::array<int, 4> widths {332, 228, 212, 368};
        const auto i = static_cast<size_t>(index);
        return {starts[i], 537, widths[i], 161};
    }
    static Rectangle<int> stationBody(int index)
    {
        return station(index).reduced(15, 0).withTrimmedTop(36).withTrimmedBottom(14);
    }
    static void panel(Graphics& g, Rectangle<int> bounds, const String& title, const String& detail = {})
    {
        using namespace warpUI;
        box(g, bounds, title == "MOTION BUFFER" ? fieldPaper : facePaper);
        auto header = bounds.reduced(1).removeFromTop(26);
        g.setColour(ink);
        g.fillRect(header);
        text(g, white, 11, title, header.reduced(8, 0));
        text(g, white, 10, detail, header.reduced(8, 0), Justification::centredRight);
    }
    static void setParameter(State& state, const char* id, float actual)
    {
        auto* param = state.getParameter(id);
        param->beginChangeGesture();
        param->setValueNotifyingHost(param->convertTo0to1(actual));
        param->endChangeGesture();
    }
    static void layOut(std::array<TextButton, 3>& buttons, Rectangle<int> area)
    {
        const auto width = (area.getWidth() - 10) / 3;
        for (auto& button : buttons)
        {
            button.setBounds(area.removeFromLeft(width));
            area.removeFromLeft(5);
        }
    }
    void strip(std::array<TextButton, 3>& buttons, const char* id, std::array<const char*, 3> labels,
               const String& tooltip, const char* clear = nullptr)
    {
        for (size_t i = 0; i < buttons.size(); ++i)
        {
            auto& button = buttons[i];
            button.setButtonText(labels[i]);
            button.setTooltip(tooltip);
            button.onClick = [this, id, i, clear]
            {
                setParameter(p.state, id, static_cast<float>(i));
                if (clear != nullptr) setParameter(p.state, clear, 0);
                refresh();
            };
            addAndMakeVisible(button);
        }
    }
    void bind(ComboBox& control, const String& id, const StringArray& entries, const String& tooltip)
    {
        control.addItemList(entries, 1);
        control.setTooltip(tooltip);
        control.setColour(ComboBox::textColourId, warpUI::ink);
        addAndMakeVisible(control);
        patchAttachment = std::make_unique<State::ComboBoxAttachment>(p.state, id, control);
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
        return {};
    }

    void refresh()
    {
        const auto stateFlags = p.flags.load();
        const bool captured = (stateFlags & 1) != 0;
        const bool printing = (stateFlags & 4) != 0;
        const bool kept = (stateFlags & 2) != 0;
        const bool host = p.hasTransport.load();
        const bool paused = host ? p.hostHold.load() : !p.localPlay.load();
        playButton.setButtonText(host ? (paused ? "FOLLOW HOST" : "HOLD DECK") : (paused ? "PLAY" : "PAUSE"));
        playButton.setToggleState(!paused && p.playing.load(), dontSendNotification);
        const int follow = roundToInt(warpUI::parameter(p, "follow"));
        const int mode = roundToInt(warpUI::parameter(p, "morph"));
        const auto show = [](std::array<TextButton, 3>& controls, int active)
        {
            for (size_t i = 0; i < controls.size(); ++i)
                controls[i].setToggleState(static_cast<int>(i) == active, dontSendNotification);
        };
        show(followMode, follow);
        show(morph, mode);
        show(memory, roundToInt(warpUI::parameter(p, "memory")));
        show(printSource, tailOnly.getToggleState() ? -1 : roundToInt(warpUI::parameter(p, "print")));
        const int solo = p.soloLayer.load();
        for (size_t i = 0; i < solos.size(); ++i)
        {
            solos[i].setVisible(captured && static_cast<int>(i) < (stateFlags >> 3));
            solos[i].setToggleState(solo == static_cast<int>(i + 1), dontSendNotification);
        }
        align.setEnabled(follow == 2);
        for (auto& button : printSource) button.setEnabled(!printing);
        tailOnly.setEnabled(!printing);
        patch.setEnabled(mode == 0);
        captureButton.setEnabled(!captured);
        captureButton.setButtonText(captured ? "SOURCE HELD" : "CAPTURE");
        freezeButton.setEnabled(captured);
        freezeButton.setToggleState(captured && p.frozenSpectrum.load(), dontSendNotification);
        captureButton.setToggleState(!captured, dontSendNotification);
        printButton.setEnabled(captured);
        printButton.setToggleState(printing, dontSendNotification);
        printButton.setButtonText(printing ? "FINISH PRINT" : "PRINT");
        keepButton.setEnabled(!kept);
        keepButton.setToggleState(kept, dontSendNotification);
        keepButton.setButtonText(kept ? "LOOP KEPT" : "KEEP LAST " + memory[static_cast<size_t>(
                                 roundToInt(warpUI::parameter(p, "memory")))].getButtonText());
        stopButton.setEnabled(kept);
        blendSurface.setEnabled(mode != 1);
        smearSurface.setEnabled(mode != 2);
    }

    void timerCallback() override
    {
        signals.tick(p);
        {
            const auto read = p.motionQueue.read(p.motionQueue.getNumReady());
            if (read.blockSize2 > 0)
                motionTrace = p.motionFrames[static_cast<size_t>(read.startIndex2 + read.blockSize2 - 1)];
            else if (read.blockSize1 > 0)
                motionTrace = p.motionFrames[static_cast<size_t>(read.startIndex1 + read.blockSize1 - 1)];
        }
        refresh();
        stack.tick();
        repaint();
    }

    Processor& p;
    warpUI::Look look;
    warpUI::StackView stack;
    warpUI::DiagramControl morphSurface, positionSurface, speedSurface, rateSurface, seamSurface, blendSurface, smearSurface;
    warpUI::SignalDisplay signals;
    MotionTrace motionTrace;
    ComboBox patch;
    std::array<TextButton, 3> followMode, printSource, memory, morph, solos;
    TextButton align{"ALIGN"}, tailOnly{"TAIL"};
    TextButton demoButton, captureButton, freezeButton, keepButton, printButton, liveButton, playButton, stopButton;
    std::unique_ptr<State::ComboBoxAttachment> patchAttachment;
    std::vector<std::unique_ptr<State::ButtonAttachment>> toggles;
};
