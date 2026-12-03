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

class Pad final : public Component, public SettableTooltipClient, private Timer
{
public:
    explicit Pad(Processor& owner) : p(owner)
    {
        trail.fill({p.shownX.load(), p.shownY.load()});
        setTooltip("drag across to move the reader and up or down for forward or reverse");
        startTimerHz(30);
    }

    void resized() override
    {
        raster = Image(Image::RGB, std::max(1, getWidth() / 2), std::max(1, getHeight() / 2), true);
    }

    void paint(Graphics& g) override
    {
        if (!raster.isValid()) return;
        Graphics px(raster);
        px.fillAll(white);
        auto area = raster.getBounds().reduced(14, 15);
        for (int i = 0; i <= 16; ++i)
        {
            const auto x = area.getX() + i * (area.getWidth() - 1) / 16;
            px.setColour(i % 4 == 0 ? grey : grid);
            for (int y = area.getY(); y < area.getBottom(); y += 2) px.fillRect(x, y, 1, 1);
        }
        for (int i = 0; i <= 8; ++i)
        {
            const auto y = area.getY() + i * (area.getHeight() - 1) / 8;
            px.setColour(i == 4 ? grey : grid);
            for (int x = area.getX(); x < area.getRight(); x += 2) px.fillRect(x, y, 1, 1);
        }
        for (size_t i = 0; i < trail.size(); ++i)
        {
            auto a = point(trail[(head + i) % trail.size()], area);
            px.setColour(i < trail.size() / 2 ? grid : grey);
            px.fillRect(a.x, a.y, 1, 1);
        }

        const auto active = point({p.shownX.load(), p.shownY.load()}, area);
        line(px, {area.getX(), active.y}, {area.getRight() - 1, active.y}, grid);
        line(px, {active.x, area.getY()}, {active.x, area.getBottom() - 1}, red);
        px.setColour(red);
        px.fillRect(active.x - 3, active.y - 3, 7, 7);
        px.setColour(white);
        px.fillRect(active.x - 1, active.y - 1, 3, 3);

        g.setImageResamplingQuality(Graphics::lowResamplingQuality);
        g.drawImage(raster, getLocalBounds().toFloat());
        g.setColour(ink);
        g.drawRect(getLocalBounds());
        text(g, ink, 11, "FORWARD", {28, 4, 110, 22});
        text(g, ink, 11, "REVERSE", {28, getHeight() - 26, 110, 22});
        const bool follow = p.state.getRawParameterValue("follow")->load() > 0;
        text(g, ink, 11, follow ? "SLICE OFFSET  >" : "SOURCE TIME  >", {getWidth() - 196, getHeight() - 26, 168, 22},
             Justification::centredRight);
    }

    void mouseDown(const MouseEvent& e) override
    {
        p.releaseMidi.fetch_or(3);
        p.state.getParameter("x")->beginChangeGesture();
        p.state.getParameter("y")->beginChangeGesture();
        move(e);
    }

    void mouseDrag(const MouseEvent& e) override { move(e); }
    void mouseUp(const MouseEvent&) override
    {
        p.state.getParameter("x")->endChangeGesture();
        p.state.getParameter("y")->endChangeGesture();
    }

private:
    static Point<int> point(Move value, Rectangle<int> area)
    {
        return {area.getX() + roundToInt(value.x * (area.getWidth() - 1)),
                area.getBottom() - 1 - roundToInt(value.y * (area.getHeight() - 1))};
    }

    void move(const MouseEvent& e)
    {
        auto area = getLocalBounds().reduced(28, 30).toFloat();
        auto x = jlimit(0.0f, 1.0f, (e.position.x - area.getX()) / (area.getWidth() - 2));
        auto y = jlimit(0.0f, 1.0f, (area.getBottom() - 2 - e.position.y) / (area.getHeight() - 2));
        if (std::abs(y - 0.5f) < 0.012f) y = 0.5f;
        p.state.getParameter("x")->setValueNotifyingHost(x);
        p.state.getParameter("y")->setValueNotifyingHost(y);
    }

    void timerCallback() override
    {
        trail[head] = {p.shownX.load(), p.shownY.load()};
        head = (head + 1) % trail.size();
        repaint();
    }

    Processor& p;
    Image raster;
    std::array<Move, 26> trail {};
    size_t head = 0;
};
} // namespace warpUI

class Editor final : public AudioProcessorEditor, private Timer
{
public:
    explicit Editor(Processor& owner) : AudioProcessorEditor(owner), p(owner), pad(owner)
    {
        setLookAndFeel(&look);
        addAndMakeVisible(pad);
        bind(followMode, "follow", {"OFF", "WALK", "SKIP"}, "choose how the reader visits the 16 cells");
        bind(align, "align", "in skip, keep the same sixteenth when changing layers");
        bind(tailOnly, "printTail", "print just the echo and diffusion return");
        bind(printSource, "print", {"MIX", "SPECTRUM", "READER"}, "choose what the next generation records");
        bind(memory, "memory", {"1 BAR", "2 BARS", "4 BARS"}, "choose how much of the recent gesture keep replays");
        bind(patch, "patch", {"SPECTRUM > POSITION", "TAIL > NEXT LAYER"}, "choose what moves the reader or selects the next layer");
        bind(morph, "morph", {"PATCH", "BLEND", "SMEAR"}, "choose what the morph gesture controls");
        bind(interference, "link", "", "drag to play the selected morph destination");
        bind(mix, "blend", "", "balance the reader against the frozen spectrum");
        bind(seam, "seam", " ms", "overlap consecutive slices");
        bind(smear, "smear", "", "overlap slices and diffuse the echo tail");
        bind(liveRate, "rateShift", " st", "trim reader speed and pitch together");
        liveRate.setDoubleClickReturnValue(true, 0.0);
        interference.onDragStart = [this] { p.releaseMidi.fetch_or(4); };
        smear.onDragStart = [this] { p.releaseMidi.fetch_or(8); };
        liveRate.onDragStart = [this] { p.releaseMidi.fetch_or(16); };

        addButton(demoButton, "DEMO", demo, "load a short sound to try the reader");
        addButton(captureButton, "CAPTURE", capture, "hold up to four beats of incoming sound");
        addButton(freezeButton, "FREEZE", freeze, "freeze a spectrum from the framed source row");
        addButton(keepButton, "KEEP", keep, "loop the recent pad and fader gestures");
        addButton(printButton, "PRINT", print, "record a new four-beat generation");
        addButton(liveButton, "LIVE", live, "return to live input capture");
        for (int row = 0; row < 4; ++row)
        {
            auto& button = rows[static_cast<size_t>(row)];
            button.setButtonText(row == 0 ? "SOURCE" : "PRINT " + String(row));
            button.setTooltip("select this row as the source for freeze");
            button.onClick = [this, row] { chooseLayer(row); };
            addAndMakeVisible(button);
        }
        refresh();
        setSize(1280, 820);
        startTimerHz(30);
    }

    ~Editor() override { setLookAndFeel(nullptr); }

    void resized() override
    {
        demoButton.setBounds(31, 108, 61, 25);
        captureButton.setBounds(98, 108, 84, 25);
        liveButton.setBounds(188, 108, 59, 25);
        freezeButton.setBounds(602, 108, 73, 25);
        printButton.setBounds(1174, 108, 76, 25);

        pad.setBounds(30, 204, 732, 248);
        liveRate.setBounds(42, 516, 212, 25);
        smear.setBounds(283, 516, 212, 25);
        memory.setBounds(524, 509, 117, 28);
        keepButton.setBounds(649, 509, 101, 28);

        patch.setBounds(810, 208, 236, 26);
        morph.setBounds(1060, 208, 185, 26);
        interference.setBounds(823, 308, 170, 23);
        mix.setBounds(1050, 308, 182, 23);

        followMode.setBounds(810, 398, 141, 27);
        align.setBounds(958, 398, 91, 27);
        seam.setBounds(1069, 455, 163, 23);

        printSource.setBounds(170, 614, 122, 26);
        tailOnly.setBounds(299, 614, 97, 26);
        for (int row = 0; row < 4; ++row) rows[static_cast<size_t>(row)].setBounds(30, rowTop + row * rowPitch, 100, 23);
    }

    void mouseDown(const MouseEvent& e) override
    {
        if (e.x >= 142 && e.x < 1248 && e.y >= rowTop && e.y < rowTop + 4 * rowPitch)
            chooseLayer((e.y - rowTop) / rowPitch);
    }

    void paint(Graphics& g) override
    {
        using namespace warpUI;
        const auto status = p.flags.load();
        const bool captured = (status & 1) != 0;
        const int prints = status >> 3;
        const int selected = std::min(p.freezeLayer.load(), prints);
        g.fillAll(desk);
        drawDesk(g);
        text(g, white, 17, "dvd.warp", {16, 0, 120, 45}, Justification::centredLeft, true);
        text(g, soft, 11, "V" + String(JucePlugin_VersionString), {114, 0, 96, 45});
        text(g, white, 11, captured ? "CAPTURED" : "LIVE INPUT", {844, 0, 212, 45}, Justification::centredRight);
        text(g, (status & 2) != 0 ? white : soft, 11, (status & 2) != 0 ? "MOTION LOOP" : "MOTION BUFFER",
             {1092, 0, 172, 45}, Justification::centredRight);

        drawSignal(g, selected, status);
        frame(g, {16, 158, 760, 400}, "READER", "XY PERFORMANCE");
        drawRate(g, {30, 464, 236, 82});
        drawSmear(g, {271, 464, 236, 82});
        tile(g, {512, 464, 250, 82}, "MOTION");
        text(g, ink, 11, (status & 2) != 0 ? "replaying recent gestures" : "choose how much motion to keep",
             {524, 485, 222, 18});

        frame(g, {792, 158, 472, 186}, "PATCH / MORPH");
        text(g, ink, 11, "CONNECTION", {810, 184, 232, 21});
        text(g, ink, 11, "MORPH TARGET", {1060, 184, 185, 21});
        drawPatch(g, {810, 244, 208, 89});
        drawBlend(g, {1031, 244, 214, 89});
        frame(g, {792, 358, 472, 200}, "FOLLOW", "16 STEPS");
        drawFollow(g, selected, captured);
        drawGrid(g, status, selected);

        g.setColour(desk);
        g.fillRect(0, 794, getWidth(), 26);
        g.setColour(rule);
        g.fillRect(0, 794, getWidth(), 1);
        text(g, white, 11, ">  " + hint(), {16, 797, getWidth() - 32, 20});
    }

private:
    using State = AudioProcessorValueTreeState;
    static constexpr int rowTop = 665, rowPitch = 29;

    void drawDesk(Graphics& g)
    {
        using namespace warpUI;
        g.setColour(deskDot);
        for (int y = 52; y < 794; y += 8)
            for (int x = 4; x < getWidth(); x += 8) g.fillRect(x, y, 2, 2);
        g.setColour(rule);
        g.fillRect(0, 45, getWidth(), 1);
    }

    void drawSignal(Graphics& g, int selected, int status)
    {
        using namespace warpUI;
        frame(g, {16, 54, 1248, 88}, "SIGNAL", "STEREO");
        text(g, ink, 12, "SOURCE", {31, 81, 210, 24});
        text(g, ink, 12, "READER", {307, 81, 120, 24});
        text(g, ink, 11, followMode.getSelectedId() > 1 ? "STEP GRID" : "XY / VARISPEED", {427, 81, 132, 24});
        text(g, ink, 12, "SPECTRUM", {307, 108, 120, 25});
        text(g, ink, 11, rowName(selected), {427, 108, 132, 25});
        text(g, ink, 12, "MONITOR", {855, 81, 160, 24});
        text(g, ink, 11, "READER + SPECTRUM", {855, 108, 167, 25});
        text(g, ink, 12, "PRINT", {1040, 81, 206, 24});
        text(g, ink, 11, (status & 4) != 0 ? "RECORDING" : String(status >> 3) + " / 3 GENERATIONS",
             {1040, 108, 132, 25});

        // The source feeds reader and spectrum in parallel. The two paths meet at print.
        line(g, {258, 107}, {282, 107}, ink);
        line(g, {282, 93}, {282, 120}, ink);
        line(g, {282, 93}, {301, 93}, ink);
        line(g, {282, 120}, {301, 120}, ink);
        line(g, {686, 93}, {825, 93}, ink);
        line(g, {686, 120}, {825, 120}, ink);
        line(g, {825, 93}, {825, 120}, ink);
        line(g, {825, 107}, {845, 107}, ink);
        line(g, {841, 103}, {845, 107}, ink);
        line(g, {841, 111}, {845, 107}, ink);
        line(g, {1025, 85}, {1025, 133}, grey);
    }

    void tile(Graphics& g, Rectangle<int> bounds, const String& name, const Component* control = nullptr)
    {
        using namespace warpUI;
        const bool active = control != nullptr && (control->isMouseOver(true) || control->hasKeyboardFocus(true));
        box(g, bounds, white, active ? red : ink);
        text(g, ink, 11, name, bounds.reduced(11, 0).removeFromTop(23));
    }

    void drawRate(Graphics& g, Rectangle<int> b)
    {
        using namespace warpUI;
        tile(g, b, "LIVE RATE", &liveRate);
        const int x0 = b.getX() + 14, y = b.getY() + 39;
        constexpr int width = 206;
        const float semitones = p.shownRate.load();
        for (int x = 0; x < width; x += 2)
        {
            const auto position = static_cast<float>(x) / width;
            const auto height = roundToInt(7 * std::sin(position * 6.2831853f * 3 * std::pow(2.0f, semitones / 12)));
            g.setColour(semitones != 0.0f || liveRate.isMouseOver(true) ? red : ink);
            g.fillRect(x0 + x, y - height, 2, 2);
        }
    }

    void drawSmear(Graphics& g, Rectangle<int> b)
    {
        using namespace warpUI;
        const bool mapped = morph.getSelectedId() == 3;
        tile(g, b, mapped ? "SMEAR  [MORPH]" : "SMEAR", &smear);
        const auto x0 = b.getX() + 14, y = b.getY() + 45;
        const auto amount = mapped ? p.shownLink.load() : p.shownSmear.load();
        for (int i = 0; i < 6; ++i)
        {
            g.setColour(ink);
            g.fillRect(x0 + i * 36, y - 10, 2, 12);
            const auto tail = roundToInt(amount * 32);
            for (int x = 2; x < tail; x += 2)
            {
                const auto height = std::max(1, 8 - x / 4);
                g.setColour(red);
                g.fillRect(x0 + i * 36 + x, y - height, 1, height);
            }
        }
    }

    void drawPatch(Graphics& g, Rectangle<int> b)
    {
        using namespace warpUI;
        tile(g, b, "MORPH AMOUNT", &interference);
        const bool tail = patch.getSelectedId() == 2;
        const auto target = morph.getSelectedId();
        auto destination = target == 2 ? "BLEND" : (target == 3 ? "SMEAR" : (tail ? "LAYER" : "POSITION"));
        auto source = target == 2 || target == 3 ? "GESTURE" : (tail ? "TAIL" : "SPECTRUM");
        const int midpoint = b.getX() + 93, y = b.getY() + 41;
        text(g, ink, 10, source, {b.getX() + 11, y - 10, 65, 20});
        text(g, ink, 10, destination, {b.getRight() - 84, y - 10, 72, 20}, Justification::centredRight);
        g.setColour(grid);
        g.fillRect(midpoint - 20, y, 58, 2);
        g.setColour(red);
        g.fillRect(midpoint - 20, y, roundToInt(58 * p.shownLink.load()), 2);
    }

    void drawBlend(Graphics& g, Rectangle<int> b)
    {
        using namespace warpUI;
        const bool mapped = morph.getSelectedId() == 2;
        tile(g, b, mapped ? "READER / SPECTRUM  [MORPH]" : "READER / SPECTRUM", &mix);
        const auto value = mapped ? p.shownLink.load() : static_cast<float>(mix.getValue());
        auto band = b.reduced(12, 0).withY(b.getY() + 31).withHeight(20);
        box(g, band, white);
        const int division = band.getRight() - 1 - roundToInt(value * (band.getWidth() - 2));
        constexpr int bayer[] {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
        for (int y = band.getY() + 2; y < band.getBottom() - 1; y += 2)
            for (int x = band.getX() + 2; x < band.getRight() - 1; x += 2)
                if (bayer[(y / 2 % 4) * 4 + x / 2 % 4] < 7)
                {
                    g.setColour(x < division ? ink : red);
                    g.fillRect(x, y, 1, 1);
                }
        g.setColour(red);
        g.fillRect(division, band.getY() + 1, 1, band.getHeight() - 2);
    }

    void drawFollow(Graphics& g, int selected, bool captured)
    {
        using namespace warpUI;
        tile(g, {1056, 389, 189, 94}, "SLICE CROSSFADE", &seam);
        const int x = 1070, y = 440;
        const int overlap = 1 + roundToInt(29 * seam.getValue() / 48.0);
        line(g, {x, y - 10}, {x + 74, y - 10}, ink, 1);
        line(g, {x + 74, y - 10}, {x + 74 + overlap, y + 5}, ink, 1);
        line(g, {x + 74, y + 5}, {x + 74 + overlap, y - 10}, red, 1);
        line(g, {x + 74 + overlap, y - 10}, {x + 159, y - 10}, red, 1);

        text(g, ink, 11, "READ POSITION", {810, 441, 224, 18});
        const auto active = captured && followMode.getSelectedId() > 1
            ? rowName(p.shownLayer.load()) + " / STEP " + two(p.shownSlice.load() + 1)
            : rowName(selected) + " / FREEZE SOURCE";
        text(g, ink, 13, active, {810, 461, 225, 22});
        box(g, {810, 498, 435, 45}, white);
        const bool tail = patch.getSelectedId() == 2;
        const String description = morph.getSelectedId() != 1
            ? "choose patch as the morph target to route this signal"
            : (tail ? "tail brightness chooses the next layer" : "spectrum level moves the reader");
        text(g, ink, 11, description, {821, 501, 340, 23});
        const int end = morph.getSelectedId() == 1 ? roundToInt(412 * p.shownLevel.load() * p.shownLink.load()) : 0;
        g.setColour(grid);
        g.fillRect(821, 531, 412, 2);
        g.setColour(red);
        g.fillRect(821, 531, end, 2);
    }

    void drawGrid(Graphics& g, int status, int selected)
    {
        using namespace warpUI;
        const bool captured = (status & 1) != 0;
        const bool following = captured && followMode.getSelectedId() > 1;
        const auto activeLayer = p.shownLayer.load();
        const auto activeStep = p.shownSlice.load();
        const bool tailRouted = p.routedTail.load() && patch.getSelectedId() == 2;
        frame(g, {16, 574, 1248, 208}, "GENERATIONS", "FRAME: FREEZE SOURCE     SOLID: ACTIVE STEP");
        text(g, ink, 11, "PRINT SOURCE", {30, 614, 137, 26});
        text(g, ink, 11, (status & 4) != 0 ? "printing the next row" : "choose a row to feed freeze",
             {424, 614, 476, 26});
        for (int step = 0; step < 16; ++step)
            text(g, ink, 10, two(step + 1), {145 + step * 69, 643, 65, 19}, Justification::centred);
        for (int row = 0; row < 4; ++row)
        {
            const auto yy = rowTop + row * rowPitch;
            const bool available = captured && row <= (status >> 3);
            if (available && row == selected)
            {
                g.setColour(red);
                g.drawRect(140, yy - 2, 1108, 27, 2);
            }
            for (int step = 0; step < 16; ++step)
            {
                const auto active = following && available && row == activeLayer && step == activeStep;
                const Rectangle<int> cell{145 + step * 69, yy + 2, 65, 19};
                box(g, cell, active ? red : (available ? white : well), step % 4 == 0 ? grey : grid);
                if (active && tailRouted) text(g, white, 10, "TAIL", cell, Justification::centred);
            }
        }
    }

    static String two(int value) { return String(value).paddedLeft('0', 2); }
    static String rowName(int row) { return row == 0 ? "SOURCE" : "PRINT " + String(row); }

    String hint()
    {
        if (auto* component = getComponentAt(getMouseXYRelative()))
            for (; component != nullptr && component != this; component = component->getParentComponent())
                if (auto* tip = dynamic_cast<SettableTooltipClient*>(component))
                    if (tip->getTooltip().isNotEmpty()) return tip->getTooltip();
        return "capture a source, move the reader, then freeze or print a generation";
    }

    void chooseLayer(int row)
    {
        const int status = p.flags.load();
        if ((status & 1) != 0 && row <= (status >> 3))
        {
            p.freezeLayer.store(row);
            repaint();
        }
    }

    void bind(ComboBox& box, const String& id, const StringArray& entries, const String& tooltip)
    {
        box.addItemList(entries, 1);
        box.setTooltip(tooltip);
        box.setColour(ComboBox::textColourId, warpUI::ink);
        addAndMakeVisible(box);
        boxes.push_back(std::make_unique<State::ComboBoxAttachment>(p.state, id, box));
    }

    void bind(TextButton& button, const String& id, const String& tooltip)
    {
        button.setTooltip(tooltip);
        button.setClickingTogglesState(true);
        addAndMakeVisible(button);
        toggles.push_back(std::make_unique<State::ButtonAttachment>(p.state, id, button));
    }

    void bind(Slider& slider, const String& id, const String& suffix, const String& tooltip)
    {
        addAndMakeVisible(slider);
        slider.setSliderStyle(Slider::LinearHorizontal);
        slider.setTextBoxStyle(Slider::TextBoxRight, false, 58, 20);
        slider.setTextValueSuffix(suffix);
        slider.setTooltip(tooltip);
        sliders.push_back(std::make_unique<State::SliderAttachment>(p.state, id, slider));
    }

    void addButton(TextButton& button, const String& title, unsigned command, const String& tooltip)
    {
        button.setButtonText(title);
        button.setTooltip(tooltip);
        button.onClick = [this, command] { p.commands.fetch_or(command); };
        addAndMakeVisible(button);
    }

    void refresh()
    {
        auto status = p.flags.load();
        const bool captured = (status & 1) != 0;
        align.setEnabled(followMode.getSelectedId() == 3);
        printSource.setEnabled(!tailOnly.getToggleState());
        captureButton.setEnabled(!captured);
        freezeButton.setEnabled(captured);
        printButton.setEnabled(captured);
        keepButton.setToggleState((status & 2) != 0, dontSendNotification);
        printButton.setToggleState((status & 4) != 0, dontSendNotification);
        for (size_t row = 0; row < rows.size(); ++row)
        {
            auto& button = rows[row];
            button.setEnabled(captured && static_cast<int>(row) <= (status >> 3));
            button.setToggleState(captured && static_cast<int>(row) == std::min(p.freezeLayer.load(), status >> 3),
                                  dontSendNotification);
        }
    }

    void timerCallback() override
    {
        refresh();
        repaint();
    }

    Processor& p;
    warpUI::Look look;
    warpUI::Pad pad;
    Slider interference, mix, seam, smear, liveRate;
    ComboBox followMode, printSource, memory, patch, morph;
    TextButton align{"ALIGNED"}, tailOnly{"TAIL ONLY"};
    TextButton demoButton, captureButton, freezeButton, keepButton, printButton, liveButton;
    std::array<TextButton, 4> rows;
    std::vector<std::unique_ptr<State::ComboBoxAttachment>> boxes;
    std::vector<std::unique_ptr<State::SliderAttachment>> sliders;
    std::vector<std::unique_ptr<State::ButtonAttachment>> toggles;
};

