#include "Processor.h"
#include <BinaryData.h>
using namespace juce;

namespace
{
// an early-90s portable keyboard: pale plastic, rubber buttons, printed legends and a grey LCD
const Colour shell (0xffd2cdc2), deep (0xffc4bfb3), body (0xffd2cdc2), edge (0xff25232b), print (0xff2a2833), dim (0xff55515c), light (0xfff1eee6),
             violet (0xff5a3d9e), teal (0xff2fb3a2), yellow (0xffe9b72f), red (0xffd6453f), lcd (0xffaebb9c), ink (0xff20261d);
constexpr int side = 48; // width of the speaker at each end

FontOptions font (float size, bool bold = false) { return FontOptions (size, bold ? Font::bold : Font::plain); }

Font nameplate (float size)
{
    static const Typeface::Ptr face = Typeface::createSystemTypefaceFor (BinaryData::logo_otf, BinaryData::logo_otfSize);
    return Font (FontOptions (face).withHeight (size));
}

// smooth blotches, 0 to 1
struct Blotch
{
    float v[32][32];
    explicit Blotch (Random& r) { for (auto& row : v) for (auto& x : row) x = r.nextFloat(); }
    float at (float x, float y) const
    {
        const int i = (int) x, j = (int) y;
        const float u = x - (float) i, w = y - (float) j, a = u * u * (3 - 2 * u), b = w * w * (3 - 2 * w);
        auto g = [&] (int p, int q) { return v[q & 31][p & 31]; };
        return (g (i, j) * (1 - a) + g (i + 1, j) * a) * (1 - b) + (g (i, j + 1) * (1 - a) + g (i + 1, j + 1) * a) * b;
    }
};

// old plastic: rough grain, yellowed patches, dirt gathered at the edges
Image agedShell (int w, int h)
{
    if (auto cached = ImageCache::getFromHashCode (0x5e5e51); cached.isValid()) return cached;
    Image im (Image::RGB, w, h, false);
    {
        Image::BitmapData d (im, Image::BitmapData::writeOnly);
        Random rnd (7);
        const Blotch big (rnd), mid (rnd), fine (rnd);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const float fx = (float) x, fy = (float) y;
                const float patch = big.at (fx / 260, fy / 260) * 0.65f + mid.at (fx / 90, fy / 90) * 0.35f;
                const float pits = fine.at (fx / 2.6f, fy / 2.6f) - 0.5f, speck = rnd.nextFloat() - 0.5f;
                const float rim = (float) jmin (x, w - 1 - x, y, h - 1 - y);
                const float dirt = std::exp (-rim / 34) * (0.10f + 0.28f * mid.at (fx / 40, fy / 40));
                const float yellow = jmax (0.0f, patch - 0.42f) * 0.9f;
                float light = 1 + pits * 0.10f + speck * 0.12f - dirt - jmax (0.0f, 0.42f - patch) * 0.35f;
                if (rnd.nextInt (2600) == 0) light -= 0.35f;
                auto part = [light] (float c) { return (uint8) jlimit (0.0f, 255.0f, c * light); };
                d.setPixelColour (x, y, Colour (part (208 + yellow * 14), part (202 - yellow * 8), part (189 - yellow * 78)));
            }
    }
    ImageCache::addImageToCache (im, 0x5e5e51);
    return im;
}

// scuffs, scratches and film grain laid over everything
Image wear (int w, int h)
{
    if (auto cached = ImageCache::getFromHashCode (0x5e5e52); cached.isValid()) return cached;
    Image im (Image::ARGB, w, h, true);
    {
        Graphics g (im);
        Random rnd (23);
        auto scratch = [&] (float x, float y, float length, float angle, float alpha, float thick)
        {
            Path p;
            p.startNewSubPath (x, y);
            const float ex = x + length * std::cos (angle), ey = y + length * std::sin (angle), bow = (rnd.nextFloat() - 0.5f) * length * 0.15f;
            p.quadraticTo ((x + ex) / 2 + bow, (y + ey) / 2 - bow, ex, ey);
            g.setColour (Colours::black.withAlpha (alpha * 0.8f));
            g.strokePath (p, PathStrokeType (thick), AffineTransform::translation (0, 1));
            g.setColour (Colours::white.withAlpha (alpha));
            g.strokePath (p, PathStrokeType (thick));
        };
        for (int i = 0; i < 90; ++i) // long light ones, mostly sideways
            scratch (rnd.nextFloat() * (float) w, rnd.nextFloat() * (float) h, 30 + rnd.nextFloat() * 190, (rnd.nextFloat() - 0.5f) * 0.9f, 0.05f + rnd.nextFloat() * 0.16f, 0.8f + rnd.nextFloat() * 0.6f);
        for (int patch = 0; patch < 16; ++patch) // rubbed areas, thickest near the edges
        {
            const bool atSide = patch % 2 == 0;
            const float cx = atSide ? (rnd.nextBool() ? 60.0f : (float) w - 60) : rnd.nextFloat() * (float) w;
            const float cy = atSide ? rnd.nextFloat() * (float) h : (rnd.nextBool() ? 40.0f : 262.0f), lean = rnd.nextFloat() * 3;
            for (int i = 0; i < 26; ++i)
                scratch (cx + (rnd.nextFloat() - 0.5f) * 110, cy + (rnd.nextFloat() - 0.5f) * 60, 8 + rnd.nextFloat() * 26, lean + rnd.nextFloat() * 0.5f, 0.08f + rnd.nextFloat() * 0.2f, 0.9f);
        }
        for (int i = 0; i < 260; ++i) // chips and dust
        {
            const float z = 0.8f + rnd.nextFloat() * 2.4f;
            g.setColour ((rnd.nextInt (3) == 0 ? Colours::white : Colour (0xff2b2118)).withAlpha (0.15f + rnd.nextFloat() * 0.35f));
            g.fillEllipse (rnd.nextFloat() * (float) w, rnd.nextFloat() * (float) h, z, z * (0.6f + rnd.nextFloat() * 0.7f));
        }
    }
    {
        Image::BitmapData d (im, Image::BitmapData::readWrite);
        Random rnd (5);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const float n = rnd.nextFloat() + rnd.nextFloat() - 1;
                d.setPixelColour (x, y, d.getPixelColour (x, y).overlaidWith ((n > 0 ? Colours::white : Colours::black).withAlpha (std::abs (n) * 0.17f)));
            }
    }
    ImageCache::addImageToCache (im, 0x5e5e52);
    return im;
}

// a speaker behind slanted slots
void speaker (Graphics& g, Rectangle<float> r, bool leftSide)
{
    for (float y = r.getY(); y < r.getBottom() - 12; y += 11)
    {
        Path slot;
        const float lean = leftSide ? 6.0f : -6.0f;
        slot.startNewSubPath (r.getX() + 3, y + 6 + lean * 0.5f);
        slot.lineTo (r.getRight() - 3, y + 6 - lean * 0.5f);
        const PathStrokeType fat (5, PathStrokeType::curved, PathStrokeType::rounded);
        g.setColour (Colours::white.withAlpha (0.6f));
        g.strokePath (slot, fat, AffineTransform::translation (0, 1.2f));
        g.setColour (edge);
        g.strokePath (slot, fat);
    }
}

struct Family { const char* name; const char* words; };
const Family families[] = {
    { "All", "" },
    { "Favourites", "" },
    { "Keys", "piano,organ,harpsichord,clavi,accordion,synth,crystal" },
    { "Guitar", "guitar,banjo,mandolin,harp" },
    { "Bass", "bass" },
    { "Strings", "violin,cello,string" },
    { "Brass", "trumpet,horn,trombone,tuba,brass" },
    { "Winds", "sax,clarinet,oboe,piccolo,flute,recorder,ocarina,woodwind" },
    { "Mallets", "carillon,timpani,drum,glocken,marimba,vibraphone,chime,percussion,drop" },
};

bool belongs (const String& name, const char* words)
{
    String n = name.toLowerCase().replace ("harpsichord", "clavi").replace ("bass clarinet", "clarinet").replace ("12string", "").replace ("funky clavi", "clavi");
    if (String (words).startsWith ("piano")) n = n.replace ("percussion", "");
    for (auto& w : StringArray::fromTokens (words, ",", "")) if (n.contains (w)) return true;
    return false;
}

struct Look : LookAndFeel_V4
{
    Look()
    {
        setColour (TextEditor::backgroundColourId, edge);
        setColour (TextEditor::outlineColourId, Colours::transparentBlack);
        setColour (TextEditor::focusedOutlineColourId, teal);
        setColour (TextEditor::textColourId, light);
        setColour (CaretComponent::caretColourId, teal);
        setColour (ScrollBar::thumbColourId, dim);
        setColour (PopupMenu::backgroundColourId, edge);
        setColour (PopupMenu::textColourId, light);
        setColour (PopupMenu::highlightedBackgroundColourId, violet.brighter (0.2f));
        setColour (PopupMenu::highlightedTextColourId, light);
        setColour (TooltipWindow::backgroundColourId, edge);
        setColour (TooltipWindow::textColourId, light);
    }

    void drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (1);
        const bool on = b.getToggleState();
        const float corner = jmin (8.0f, r.getHeight() * 0.36f);
        const Colour c = (on ? violet : Colour (0xff4b4854)).brighter (over && ! down ? 0.15f : 0.0f);
        g.setColour (Colours::white.withAlpha (0.55f));
        g.fillRoundedRectangle (r.translated (0, 1), corner);
        g.setColour (edge);
        g.fillRoundedRectangle (r, corner);
        const auto top = r.reduced (1).withTrimmedBottom (down ? 0.0f : 2.0f).translated (0, down ? 1.0f : 0.0f);
        g.setGradientFill (ColourGradient (c.brighter (0.18f), 0, top.getY(), c.darker (0.12f), 0, top.getBottom(), false));
        g.fillRoundedRectangle (top, corner - 1);
        if (b.hasKeyboardFocus (false)) { g.setColour (yellow); g.drawRoundedRectangle (r, corner, 1.4f); }
    }

    void drawButtonText (Graphics& g, TextButton& b, bool, bool) override
    {
        g.setColour (light);
        g.setFont (font (12, true));
        g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 0), Justification::centred, 1, 0.8f);
    }

    void drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider& s) override
    {
        const auto c = Rectangle<int> (x, y, w, h).toFloat().getCentre();
        const float r = (float) jmin (w, h) * 0.5f - 1, from = -2.4f, to = 2.4f, now = from + pos * (to - from);
        for (int i = 0; i <= 10; ++i)
        {
            const float a = from + (float) i * 0.1f * (to - from);
            g.setColour (i % 5 == 0 ? print : dim);
            g.drawLine ({ c.getPointOnCircumference (r - 2.5f, a), c.getPointOnCircumference (r + (i % 5 == 0 ? 0.5f : -0.5f), a) }, i % 5 == 0 ? 1.4f : 0.9f);
        }
        const float k = r - 4.5f;
        g.setColour (Colours::black.withAlpha (0.25f));
        g.fillEllipse (Rectangle<float> (k * 2, k * 2).withCentre (c.translated (0, 2)));
        g.setGradientFill (ColourGradient (Colour (0xff6a6675), c.x, c.y - k, Colour (0xff34313c), c.x, c.y + k, false));
        g.fillEllipse (Rectangle<float> (k * 2, k * 2).withCentre (c));
        g.setColour (s.isMouseOverOrDragging() ? Colour (0xff6f6b7a) : Colour (0xff4f4b59));
        g.fillEllipse (Rectangle<float> (k * 1.5f, k * 1.5f).withCentre (c));
        g.setColour (yellow);
        g.drawLine ({ c.getPointOnCircumference (k * 0.3f, now), c.getPointOnCircumference (k - 1, now) }, 2.4f);
    }

    // panel sliders with printed ticks
    void drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle style, Slider& s) override
    {
        if (style == Slider::LinearBar)
        {
            g.setColour (edge);
            g.fillRoundedRectangle (s.getLocalBounds().toFloat(), 3);
            g.setColour (violet.withAlpha (0.5f));
            g.fillRoundedRectangle (s.getLocalBounds().toFloat().withRight (jmax (4.0f, pos)), 3);
            return;
        }
        const float mid = (float) x + (float) w * 0.5f;
        g.setColour (ink.withAlpha (0.75f));
        for (int i = 0; i <= 10; ++i)
        {
            const float ty = (float) y + (float) (h * i) / 10.0f, len = i % 5 == 0 ? 6.0f : 3.0f;
            g.fillRect (mid - 13 - len, ty - 0.5f, len, 1.0f);
            g.fillRect (mid + 13, ty - 0.5f, len, 1.0f);
        }
        g.setColour (edge);
        g.fillRoundedRectangle (mid - 2.5f, (float) y - 4, 5, (float) h + 8, 2.5f);
        const Rectangle<float> cap (mid - 11, pos - 7, 22, 14);
        g.setColour (edge);
        g.fillRoundedRectangle (cap.translated (0, 2), 2);
        const Colour top = s.getName() == "volume" ? red : Colour (0xff4b4854);
        g.setGradientFill (ColourGradient (top.brighter (s.isMouseOverOrDragging() ? 0.45f : 0.2f), 0, cap.getY(), top.darker (0.7f), 0, cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 2);
        g.setColour (light);
        g.fillRect (cap.getX(), pos - 1, cap.getWidth(), 2.0f);
    }
};

//============================================================================== the printed voice list, which is also the browser
struct VoiceList : Component, SettableTooltipClient
{
    static constexpr int rows = 20, rowH = 17, columns = 5;
    std::vector<VoiceEntry> all;
    std::vector<int> shown;
    StringArray favourites;
    String selected;
    int hover = -1, columnW = 180;
    std::function<void (const String&)> onPick, onFavourite;

    VoiceList() { setWantsKeyboardFocus (true); setTitle ("Voice list"); }

    Rectangle<int> cell (int i) const { return { (i / rows) * columnW, (i % rows) * rowH, columnW, rowH }; }
    int at (Point<int> p) const
    {
        if (p.x < 0 || p.y < 0 || p.y >= rows * rowH) return -1;
        const int i = (p.x / columnW) * rows + p.y / rowH;
        return i < (int) shown.size() ? i : -1;
    }
    int selectedIndex() const
    {
        for (int i = 0; i < (int) shown.size(); ++i) if (all[(size_t) shown[(size_t) i]].path == selected) return i;
        return -1;
    }

    void paint (Graphics& g) override
    {
        const auto clip = g.getClipBounds();
        for (int i = 0; i < (int) shown.size(); ++i)
        {
            const auto c = cell (i);
            if (! c.intersects (clip)) continue;
            const auto& v = all[(size_t) shown[(size_t) i]];
            const bool on = v.path == selected, fav = favourites.contains (v.path);
            const auto r = c.reduced (2, 0).toFloat();
            if (on) { g.setColour (violet); g.fillRoundedRectangle (r, 2); }
            else if (i == hover) { g.setColour (Colours::black.withAlpha (0.09f)); g.fillRoundedRectangle (r, 2); }
            g.setFont (font (12, true));
            g.setColour (on ? yellow : violet);
            g.drawText (String (v.number).paddedLeft ('0', 2), c.getX() + 6, c.getY(), 26, rowH, Justification::left);
            g.setFont (font (12.5f, on));
            g.setColour (on ? light : print);
            g.drawText (v.name, c.getX() + 32, c.getY(), columnW - 52, rowH, Justification::left);
            if (fav || i == hover)
            {
                Path star;
                star.addStar ({ (float) c.getRight() - 12, (float) c.getCentreY() }, 5, 2.4f, 5.5f);
                g.setColour (fav ? (on ? yellow : red) : dim);
                if (fav) g.fillPath (star); else g.strokePath (star, PathStrokeType (1));
            }
        }
    }

    void mouseMove (const MouseEvent& e) override
    {
        const int i = at (e.getPosition());
        if (i == hover) return;
        hover = i;
        repaint();
    }
    void mouseExit (const MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const MouseEvent& e) override
    {
        const int i = at (e.getPosition());
        if (i < 0) return;
        const String path = all[(size_t) shown[(size_t) i]].path;
        if (e.x > cell (i).getRight() - 22) onFavourite (path); else onPick (path);
    }
    String getTooltip() override
    {
        const int i = at (getMouseXYRelative());
        return i >= 0 && getMouseXYRelative().x > cell (i).getRight() - 22 ? "Add or remove favourite" : String();
    }

    void step (int by)
    {
        if (shown.empty()) return;
        const int now = selectedIndex(), n = (int) shown.size();
        const int to = now < 0 ? (by > 0 ? 0 : n - 1) : jlimit (0, n - 1, now + by);
        if (to != now) onPick (all[(size_t) shown[(size_t) to]].path);
    }
    bool keyPressed (const KeyPress& k) override
    {
        if (k == KeyPress::downKey) step (1);
        else if (k == KeyPress::upKey) step (-1);
        else if (k == KeyPress::rightKey) step (rows);
        else if (k == KeyPress::leftKey) step (-rows);
        else if (k == KeyPress::returnKey && selected.isNotEmpty()) onPick (selected);
        else return false;
        return true;
    }
};

//============================================================================== 49 keys, C1 to C5
struct Keyboard : Component
{
    static constexpr int first = 36, last = 84, whites = 29;
    MidiKeyboardState& keys;
    int held = -1;
    explicit Keyboard (MidiKeyboardState& k) : keys (k) { setTitle ("Keyboard"); }

    static bool black (int n) { return (1 << (n % 12)) & 0b010101001010; }
    Rectangle<float> key (int note) const
    {
        const float w = (float) getWidth() / whites;
        int white = 0;
        for (int n = first; n < note; ++n) white += ! black (n);
        if (black (note)) return { (float) white * w - w * 0.3f, 0, w * 0.6f, (float) getHeight() * 0.62f };
        return { (float) white * w, 0, w, (float) getHeight() };
    }

    void paint (Graphics& g) override
    {
        for (int pass = 0; pass < 2; ++pass)
            for (int n = first; n <= last; ++n)
            {
                if (black (n) != (pass == 1)) continue;
                const auto r = key (n).reduced (0.7f, 0);
                const bool down = keys.isNoteOnForChannels (0xffff, n);
                g.setColour (down ? teal : pass == 1 ? Colour (0xff1c1b20) : Colour (0xffece4cd));
                Path p;
                p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 3, 3, false, false, true, true);
                g.fillPath (p);
                if (pass == 1 && ! down)
                {
                    g.setColour (Colour (0xff3b3942));
                    g.fillRect (r.reduced (3, 0).withTrimmedBottom (7));
                }
                if (pass == 0 && n % 12 == 0)
                {
                    g.setColour (down ? edge : Colour (0xff77737c));
                    g.setFont (font (11));
                    g.drawText ("C" + String (n / 12 - 2), r.withTop (r.getBottom() - 18), Justification::centred);
                }
            }
        g.setColour (Colour (0xff6b2a32));
        g.fillRect (0, 0, getWidth(), 3); // the strip of felt behind the keys
    }

    int at (Point<float> p) const
    {
        for (int pass = 1; pass >= 0; --pass)
            for (int n = first; n <= last; ++n)
                if (black (n) == (pass == 1) && key (n).contains (p)) return n;
        return -1;
    }
    void play (const MouseEvent& e)
    {
        const int n = at (e.position);
        if (n == held) return;
        if (held >= 0) keys.noteOff (1, held, 0);
        held = n;
        if (n >= 0) keys.noteOn (1, n, jlimit (0.2f, 1.0f, e.position.y / key (n).getHeight() + 0.1f));
        repaint();
    }
    void mouseDown (const MouseEvent& e) override { play (e); }
    void mouseDrag (const MouseEvent& e) override { play (e); }
    void mouseUp (const MouseEvent&) override { if (held >= 0) keys.noteOff (1, held, 0); held = -1; repaint(); }
};

//============================================================================== the sample, with start, loop and end markers to drag
struct Wave : Component, SettableTooltipClient
{
    Peser& proc;
    Bank::Ptr bank;
    int root = -1, drag = -1;
    bool flipped = false;
    std::vector<std::pair<float, float>> shape;
    explicit Wave (Peser& p) : proc (p) { setTitle ("Waveform"); setTooltip ("Drag the Start, Loop and End markers"); }

    const Sample* sample() const { return bank != nullptr ? bank->find (root) : nullptr; }
    float xAt (double percent) const { return (float) (percent * 0.01 * getWidth()); }

    void update()
    {
        auto b = proc.getBank();
        const int r = proc.engine.lastRoot;
        const bool f = proc.value (P::reverse) > 0.5f;
        if (b != bank || r != root || f != flipped || (int) shape.size() != getWidth())
        {
            bank = b; root = r; flipped = f;
            shape.assign ((size_t) getWidth(), {});
            if (auto* s = sample())
                for (int i = 0; i < getWidth(); ++i)
                {
                    const int a = (int) ((int64) s->length * i / getWidth()), n = jmax (1, (int) ((int64) s->length * (i + 1) / getWidth()) - a);
                    const auto m = s->audio.findMinMax (0, a, jmin (n, s->length - a));
                    shape[(size_t) (f ? getWidth() - 1 - i : i)] = { m.getStart(), m.getEnd() };
                }
        }
        repaint();
    }

    // the loop as percentages, or an empty range
    Range<float> loop() const
    {
        const int kind = proc.value (P::mode) > 0.5f ? 0 : roundToInt (proc.value (P::loop));
        auto* s = sample();
        if (kind == 0 || s == nullptr) return {};
        if (kind == 2) return { proc.value (P::loopstart), jmax (proc.value (P::loopstart), proc.value (P::end)) };
        if (! s->loops()) return {};
        float a = 100.0f * (float) s->loopStart / (float) s->length, b = 100.0f * (float) s->loopEnd / (float) s->length;
        if (flipped) { const float t = a; a = 100 - b; b = 100 - t; }
        const float over = jmax (0.0f, b - proc.value (P::end));
        return { jmax (0.0f, a - over), jmax (0.0f, b - over) };
    }

    void paint (Graphics& g) override
    {
        const float h = (float) getHeight(), mid = h * 0.5f + 8, amp = h * 0.5f - 14;
        g.setColour (edge);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 3);
        const float a = xAt (proc.value (P::start)), b = xAt (proc.value (P::end));
        const auto l = loop();
        if (! l.isEmpty()) { g.setColour (teal.withAlpha (0.16f)); g.fillRect (xAt (l.getStart()), 18.0f, xAt (l.getLength()), h - 18); }
        for (int i = 0; i < (int) shape.size(); ++i)
        {
            const auto [lo, hi] = shape[(size_t) i];
            g.setColour ((float) i >= a && (float) i <= b ? lcd : lcd.withAlpha (0.25f));
            g.fillRect ((float) i, mid - hi * amp, 1.0f, jmax (1.0f, (hi - lo) * amp));
        }
        g.setColour (light);
        for (auto& head : proc.engine.heads) if (const float p = head; p >= 0) g.fillRect (p * (float) getWidth(), 18.0f, 1.5f, h - 18);
        flag (g, a, "Start", red, true);
        flag (g, b, "End", red, false);
        if (! l.isEmpty()) flag (g, xAt (l.getStart()), "Loop", teal, true);
        if (bank == nullptr) { g.setColour (light); g.setFont (font (14)); g.drawText ("Pick a voice to see its sample", getLocalBounds(), Justification::centred); }
    }
    void flag (Graphics& g, float x, const char* t, Colour c, bool right)
    {
        const float line = jlimit (0.0f, (float) getWidth() - 2, x - 1);
        g.setColour (c);
        g.fillRect (line, 0.0f, 2.0f, (float) getHeight());
        const Rectangle<float> r (right ? line : line - 34, 0, 36, 15);
        g.fillRect (r);
        g.setColour (edge);
        g.setFont (font (11, true));
        g.drawText (t, r, Justification::centred);
    }

    void mouseDown (const MouseEvent& e) override
    {
        const auto l = loop();
        const float x[] = { xAt (proc.value (P::start)), xAt (proc.value (P::end)), l.isEmpty() ? -1000.0f : xAt (l.getStart()) };
        const float grab[] = { x[0] + 14, x[1] - 14, x[2] + 14 };
        drag = 0;
        for (int i = 1; i < 3; ++i) if (std::abs (e.position.x - grab[i]) < std::abs (e.position.x - grab[drag])) drag = i;
        if (std::abs (e.position.x - grab[drag]) > 30) { drag = -1; return; }
        if (drag == 2 && roundToInt (proc.value (P::loop)) == 1) // moving the loop by hand takes over from Auto
        {
            put (P::loopstart, l.getStart());
            put (P::loop, 2);
        }
        offset = e.position.x - x[drag];
        proc.state.getParameter (Peser::id (target()))->beginChangeGesture();
    }
    void mouseDrag (const MouseEvent& e) override
    {
        if (drag < 0) return;
        const float at = (e.position.x - offset) / (float) getWidth() * 100, s = proc.value (P::start), end = proc.value (P::end);
        const float to = drag == 0 ? jlimit (0.0f, end - 1, at) : drag == 1 ? jlimit (s + 1, 100.0f, at) : jlimit (s, end - 0.5f, at);
        auto* p = proc.state.getParameter (Peser::id (target()));
        p->setValueNotifyingHost (p->convertTo0to1 (to));
        repaint();
    }
    void mouseUp (const MouseEvent&) override { if (drag >= 0) proc.state.getParameter (Peser::id (target()))->endChangeGesture(); drag = -1; }
    int target() const { return drag == 0 ? P::start : drag == 1 ? P::end : P::loopstart; }
    void put (int id, float v)
    {
        auto* p = proc.state.getParameter (Peser::id (id));
        p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (v)); p->endChangeGesture();
    }
    float offset = 0;
};

// a labelled knob that shows its value underneath
struct Knob : Component
{
    Slider slider;
    String label;
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> link;
    Knob (Peser& p, int id, const char* l) : label (l)
    {
        auto* param = p.state.getParameter (Peser::id (id));
        slider.setTitle (param->getName (64));
        slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
        slider.onValueChange = [this] { repaint(); };
        link = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.state, Peser::id (id), slider);
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        addAndMakeVisible (slider);
    }
    void resized() override { slider.setBounds ((getWidth() - 40) / 2, 13, 40, 38); }
    void paint (Graphics& g) override
    {
        g.setFont (font (11, true));
        g.setColour (print);
        g.drawText (label, 0, 0, getWidth(), 13, Justification::centred);
        g.setFont (font (11));
        g.setColour (dim);
        g.drawText (slider.getTextFromValue (slider.getValue()), 0, 50, getWidth(), 13, Justification::centred);
    }
};

// a button that opens a menu of choices
struct Menu : TextButton
{
    Peser& proc; int id;
    Menu (Peser& p, int i) : proc (p), id (i)
    {
        setTitle (p.state.getParameter (Peser::id (i))->getName (64));
        onClick = [this] { open(); };
    }
    void open()
    {
        PopupMenu m;
        m.setLookAndFeel (&getLookAndFeel());
        const auto items = param()->choices;
        for (int k = 0; k < items.size(); ++k) m.addItem (k + 1, items[k], true, k == param()->getIndex());
        Component::SafePointer<Menu> safe (this);
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this), [safe] (int r) { if (safe != nullptr && r > 0) safe.getComponent()->pick (r - 1); });
    }
    AudioParameterChoice* param() const { return dynamic_cast<AudioParameterChoice*> (proc.state.getParameter (Peser::id (id))); }
    void pick (int k) { auto* p = param(); p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 ((float) k)); p->endChangeGesture(); update(); }
    void update() { setButtonText (param()->getCurrentChoiceName()); }
};

// the drawn envelope; drag its corners
struct Shape : Component
{
    Peser& proc;
    int first = P::attack, corner = -1;
    explicit Shape (Peser& p) : proc (p) { setTitle ("Envelope"); }
    float span (int i) const { return 6 + (float) proc.state.getParameter (Peser::id (first + i))->getValue() * ((float) getWidth() * 0.29f - 8); }
    std::array<Point<float>, 4> points() const
    {
        const float top = 6, bottom = (float) getHeight() - 5, s = bottom - (bottom - top) * proc.value (first + 2) * 0.01f;
        const float a = 4 + span (0), d = a + span (1), r = (float) getWidth() * 0.71f;
        return { Point<float> { a, top }, { d, s }, { jmax (d, r), s }, { jmax (d, r) + span (3), bottom } };
    }
    void paint (Graphics& g) override
    {
        g.setColour (edge);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 3);
        const auto p = points();
        Path line;
        line.startNewSubPath (4, (float) getHeight() - 5);
        for (auto q : p) line.lineTo (q);
        Path fill (line);
        fill.closeSubPath();
        g.setColour (lcd.withAlpha (0.18f));
        g.fillPath (fill);
        g.setColour (lcd);
        g.strokePath (line, PathStrokeType (1.6f));
        for (int i : { 0, 1, 3 }) g.fillEllipse (Rectangle<float> (7, 7).withCentre (p[(size_t) i]));
    }
    void mouseDown (const MouseEvent& e) override
    {
        const auto p = points();
        corner = 0;
        for (int i : { 1, 3 }) if (p[(size_t) i].getDistanceFrom (e.position) < p[(size_t) corner].getDistanceFrom (e.position)) corner = i;
        from[0] = param (corner)->getValue(); from[1] = param (2)->getValue();
        param (corner)->beginChangeGesture();
        if (corner == 1) param (2)->beginChangeGesture();
    }
    void mouseDrag (const MouseEvent& e) override
    {
        param (corner)->setValueNotifyingHost (jlimit (0.0f, 1.0f, from[0] + (float) e.getDistanceFromDragStartX() / ((float) getWidth() * 0.29f - 8)));
        if (corner == 1) param (2)->setValueNotifyingHost (jlimit (0.0f, 1.0f, from[1] - (float) e.getDistanceFromDragStartY() / (float) (getHeight() - 11)));
        repaint();
    }
    void mouseUp (const MouseEvent&) override { param (corner)->endChangeGesture(); if (corner == 1) param (2)->endChangeGesture(); }
    RangedAudioParameter* param (int i) const { return proc.state.getParameter (Peser::id (first + i)); }
    float from[2] {};
};

//============================================================================== the Sound page
struct SoundPage : Component
{
    Peser& proc;
    Wave wave;
    Shape shape;
    OwnedArray<Knob> knobs, envKnobs;
    OwnedArray<Menu> menus;
    OwnedArray<TextButton> envTabs;
    int env = 0;

    explicit SoundPage (Peser& p) : proc (p), wave (p), shape (p)
    {
        addAndMakeVisible (wave);
        addAndMakeVisible (shape);
        auto knob = [this] (int id, const char* l, int section, int i)
        {
            auto* k = knobs.add (new Knob (proc, id, l));
            addAndMakeVisible (k);
            k->setBounds (left (section) + 8 + (i % 3) * 58, 194 + (i / 3) * 68, 58, 66);
        };
        knob (P::tone, "Freq", 0, 0);       knob (P::res, "Res", 0, 1);         knob (P::drive, "Drive", 0, 2);
        knob (P::fenv, "Env", 0, 3);        knob (P::keytrack, "Key", 0, 4);    knob (P::lfofilter, "LFO", 0, 5);
        knob (P::lforate, "Rate", 2, 0);    knob (P::lfoattack, "Attack", 2, 1); knob (P::lfopitch, "Pitch", 2, 2);
        knob (P::lfovolume, "Volume", 2, 3); knob (P::lfopan, "Pan", 2, 4);
        knob (P::transpose, "Transpose", 3, 0); knob (P::detune, "Detune", 3, 1); knob (P::voices, "Voices", 3, 2);
        knob (P::glide, "Glide", 3, 3);     knob (P::spread, "Spread", 3, 4);   knob (P::pan, "Pan", 3, 5);
        auto menu = [this] (int id, int x, int w) { auto* m = menus.add (new Menu (proc, id)); addAndMakeVisible (m); m->setBounds (x, 164, w, 22); };
        menu (P::ftype, left (0) + 100, 76);
        menu (P::lfoshape, left (2) + 50, 70);
        menu (P::lfosync, left (2) + 124, 54);
        menu (P::glidemode, left (3) + 92, 86);
        const char* tabs[] = { "Amp", "Filter", "Pitch" };
        for (int i = 0; i < 3; ++i)
        {
            auto* t = envTabs.add (new TextButton (tabs[i]));
            t->setTitle (String (tabs[i]) + " envelope");
            t->setRadioGroupId (5);
            t->setClickingTogglesState (true);
            t->setBounds (left (1) + 96 + i * 64, 164, 60, 22);
            t->onClick = [this, i] { if (envTabs[i]->getToggleState()) pickEnv (i); };
            addAndMakeVisible (t);
        }
        envTabs[0]->setToggleState (true, dontSendNotification);
        shape.setBounds (left (1) + 8, 194, 278, 62);
        wave.setBounds (0, 0, 900, 150);
        pickEnv (0);
    }

    static int left (int section) { const int x[] = { 0, 194, 498, 706 }; return x[section]; }
    static int width (int section) { const int w[] = { 186, 296, 200, 194 }; return w[section]; }

    void pickEnv (int i)
    {
        env = i;
        static const int firsts[] = { P::attack, P::fattack, P::pattack }, amounts[] = { -1, P::fenv, P::penv };
        shape.first = firsts[i];
        envKnobs.clear();
        const char* names[] = { "Attack", "Decay", "Sustain", "Release", "Amount" };
        const int n = i == 0 ? 4 : 5;
        for (int k = 0; k < n; ++k)
        {
            auto* e = envKnobs.add (new Knob (proc, k < 4 ? firsts[i] + k : amounts[i], names[k]));
            e->setBounds (left (1) + 8 + k * 278 / n, 262, 278 / n, 66);
            addAndMakeVisible (e);
        }
        shape.repaint();
    }

    void update() { wave.update(); shape.repaint(); for (auto* m : menus) m->update(); }

    void paint (Graphics& g) override
    {
        const char* names[] = { "Filter", "Envelope", "LFO", "Voice" };
        for (int i = 0; i < 4; ++i)
        {
            g.setColour (Colours::white.withAlpha (0.16f));
            g.fillRoundedRectangle ((float) left (i), 158, (float) width (i), 176, 4);
            g.setColour (dim.withAlpha (0.35f));
            g.drawRoundedRectangle ((float) left (i) + 0.5f, 158.5f, (float) width (i) - 1, 175, 4, 1);
            g.setColour (violet);
            g.setFont (nameplate (16));
            g.drawText (names[i], left (i) + 10, 164, 90, 22, Justification::left);
        }
    }
};

//==============================================================================
void digit (Graphics& g, Rectangle<float> r, int n)
{
    static const int lit[] = { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
    const float t = r.getWidth() * 0.18f, x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight(), m = h * 0.5f, gap = 1.2f;
    auto across = [&] (float cy) { Path p; const float a = x + t * 0.5f + gap, b = x + w - t * 0.5f - gap, k = t * 0.5f;
        p.startNewSubPath (a, cy); p.lineTo (a + k, cy - k); p.lineTo (b - k, cy - k); p.lineTo (b, cy); p.lineTo (b - k, cy + k); p.lineTo (a + k, cy + k); p.closeSubPath(); return p; };
    auto downward = [&] (float cx, float top, float bottom) { Path p; const float a = top + gap, b = bottom - gap, k = t * 0.5f;
        p.startNewSubPath (cx, a); p.lineTo (cx + k, a + k); p.lineTo (cx + k, b - k); p.lineTo (cx, b); p.lineTo (cx - k, b - k); p.lineTo (cx - k, a + k); p.closeSubPath(); return p; };
    const float l = x + t * 0.5f, rr = x + w - t * 0.5f, top = y + t * 0.5f, mid = y + m, bot = y + h - t * 0.5f;
    const Path seg[] = { across (top), downward (rr, top, mid), downward (rr, mid, bot), across (bot), downward (l, mid, bot), downward (l, top, mid), across (mid) };
    for (int i = 0; i < 7; ++i)
    {
        g.setColour (ink.withAlpha (n >= 0 && (lit[n] >> i & 1) ? 0.95f : 0.06f));
        g.fillPath (seg[i]);
    }
}
}

//==============================================================================
class Editor : public AudioProcessorEditor, public FileDragAndDropTarget, private ChangeListener, private Timer
{
public:
    explicit Editor (Peser& p) : AudioProcessorEditor (p), proc (p), keyboard (p.keys), sound (p)
    {
        setLookAndFeel (&look);
        for (int i = 0; i < 5; ++i)
        {
            auto& s = sliders[i];
            s.setName (ids[i]);
            s.setTitle (names[i]);
            s.setSliderStyle (Slider::LinearVertical);
            s.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
            addAndMakeVisible (s);
            links[i] = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, ids[i], s);
            auto* param = proc.state.getParameter (ids[i]);
            s.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
            s.onValueChange = [this] { repaint (sliderArea); };
        }

        for (auto* b : { &previous, &next, &octaveDown, &octaveUp, &folder, &voicesTab, &soundTab, &reset }) addAndMakeVisible (*b);
        previous.setTooltip ("Previous voice");
        next.setTooltip ("Next voice");
        previous.onClick = [this] { list.step (-1); };
        next.onClick = [this] { list.step (1); };
        octaveDown.onClick = [this] { shiftOctave (-1); };
        octaveUp.onClick = [this] { shiftOctave (1); };
        folder.onClick = [this] { chooseFolder(); };

        for (int i = 0; i < (int) std::size (families); ++i)
        {
            auto* b = tabs.add (new TextButton (families[i].name));
            b->setRadioGroupId (1);
            b->setClickingTogglesState (true);
            b->setToggleState (i == 0, dontSendNotification);
            b->onClick = [this, i] { if (tabs[i]->getToggleState()) { family = i; filter(); } };
            addAndMakeVisible (b);
        }

        addChildComponent (sound);
        for (auto* b : { &voicesTab, &soundTab })
        {
            b->setRadioGroupId (2);
            b->setClickingTogglesState (true);
            b->onClick = [this] { showPage(); };
        }
        voicesTab.setToggleState (true, dontSendNotification);
        reset.setTooltip ("Put every control except Volume back to its starting point");
        reset.onClick = [this] { proc.resetSound(); };
        const int kinds[] = { P::mode, P::mode, P::loop, P::loop, P::loop, P::reverse };
        const int picks[] = { 0, 1, 0, 1, 2, 1 };
        const char* captions[] = { "Classic", "One-Shot", "No loop", "Auto", "Manual", "Reverse" };
        const char* hints[] = { "The note lasts while the key is held", "The whole sample plays from one tap", "The sample plays once", "Finds a smooth loop for each note", "Loops between the Loop and End markers", "Plays the sample backwards" };
        for (int i = 0; i < 6; ++i)
        {
            auto* b = modes.add (new TextButton (captions[i]));
            b->setTooltip (hints[i]);
            b->onClick = [this, id = kinds[i], pick = picks[i]]
            {
                sound.wave.put (id, id == P::reverse && proc.value (id) > 0.5f ? 0.0f : (float) pick);
                showModes();
            };
            addChildComponent (b);
        }
        fade.setSliderStyle (Slider::LinearBar);
        fade.setTitle ("Loop fade");
        fade.setTooltip ("Blends the two ends of a Manual loop");
        fade.setColour (Slider::trackColourId, violet.withAlpha (0.45f));
        fade.setColour (Slider::backgroundColourId, edge);
        fade.setColour (Slider::textBoxTextColourId, light);
        fade.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        fadeLink = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.state, "fade", fade);
        addChildComponent (fade);

        search.setTextToShowWhenEmpty ("Search voices", light.withAlpha (0.65f));
        search.setFont (font (13));
        search.setTitle ("Search voices");
        search.setIndents (8, 5);
        search.onTextChange = [this] { filter(); };
        search.onEscapeKey = [this] { search.clear(); list.grabKeyboardFocus(); };
        search.onReturnKey = [this] { list.grabKeyboardFocus(); if (list.selectedIndex() < 0) list.step (1); };
        addAndMakeVisible (search);

        list.onPick = [this] (const String& path) { proc.selectVoice (path, true); };
        list.onFavourite = [this] (const String& path) { proc.toggleFavourite (path); refresh(); };
        view.setViewedComponent (&list, false);
        view.setScrollBarsShown (false, true);
        view.setScrollBarThickness (8);
        addAndMakeVisible (view);
        addAndMakeVisible (keyboard);

        proc.addChangeListener (this);
        proc.openLastLibrary();
        plastic = agedShell ((panel + side * 2) * 2, 1292);
        scuffs = wear ((panel + side * 2) * 2, 1292);
        setSize (panel + side * 2, 646);
        showPage();
        refresh();
        startTimerHz (30);
    }

    ~Editor() override
    {
        proc.removeChangeListener (this);
        if (keyboard.held >= 0) proc.keys.noteOff (1, keyboard.held, 0);
        setLookAndFeel (nullptr);
    }

    void resized() override
    {
        previous.setBounds (577, 28, 34, 40);
        next.setBounds (577, 72, 34, 40);
        octaveDown.setBounds (24, 88, 30, 24);
        octaveUp.setBounds (106, 88, 30, 24);
        for (int i = 0; i < 5; ++i) sliders[i].setBounds (628 + i * 58, 24, 56, 82);
        voicesTab.setBounds (20, 146, 60, 24);
        soundTab.setBounds (82, 146, 60, 24);
        sound.setBounds (20, 184, 900, 340);
        const int modeX[] = { 160, 224, 312, 376, 430, 720 }, modeW[] = { 62, 74, 62, 52, 62, 66 };
        for (int i = 0; i < 6; ++i) modes[i]->setBounds (modeX[i], 146, modeW[i], 24);
        fade.setBounds (546, 146, 150, 24);
        reset.setBounds (818, 146, 102, 24);
        int x = 158;
        const int widths[] = { 34, 78, 44, 52, 44, 56, 48, 52, 58 };
        for (int i = 0; i < tabs.size(); ++i) { tabs[i]->setBounds (x, 146, widths[i], 24); x += widths[i] + 2; }
        search.setBounds (650, 146, 160, 24);
        folder.setBounds (818, 146, 102, 24);
        view.setBounds (20, 184, 900, VoiceList::rows * VoiceList::rowH + 8);
        keyboard.setBounds (20, 542, 900, 104);
        layOutList();
        for (auto* c : getChildren()) if (c != &tips) c->setTopLeftPosition (c->getX() + side, c->getY());
    }

    void paint (Graphics& g) override
    {
        const float h = (float) getHeight();
        g.drawImage (plastic, getLocalBounds().toFloat());
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.4f), 0, 0, Colours::transparentWhite, 0, 26, false));
        g.fillRect (0, 0, getWidth(), 26);
        speaker (g, { 6, 150, side - 14, 376 }, true);
        speaker (g, { (float) (panel + side) + 8, 150, side - 14, 376 }, false);
        if (dropping) { g.setColour (violet); g.drawRect (getLocalBounds(), 4); }
        g.addTransform (AffineTransform::translation ((float) side, 0));

        // three printed stripes, then the voice panel
        const Colour stripes[] = { violet, teal, yellow };
        for (int i = 0; i < 3; ++i) { g.setColour (stripes[i]); g.fillRect (-side, 129 + i * 3, getWidth(), 2); }
        g.setColour (Colour (0xff8d8268).withAlpha (0.2f));
        g.fillRoundedRectangle (4, 141, panel - 8, 388, 8);
        g.setColour (Colours::black.withAlpha (0.18f));
        g.drawRoundedRectangle (4.5f, 141.5f, panel - 9, 387, 8, 1);
        g.setColour (edge);
        g.fillRoundedRectangle (14, 536, panel - 28, h - 526, 6);

        g.setFont (nameplate (36).withExtraKerningFactor (-0.03f));
        g.setColour (violet);
        g.drawText ("PESER", 22, 12, 148, 40, Justification::left);
        g.setColour (ink);
        g.setFont (font (11, true));
        g.drawText ("by Jemsii", 26, 53, 110, 14, Justification::left);
        g.setFont (font (11));
        g.drawText ("Octave", 24, 72, 112, 14, Justification::centred);
        const int semis = roundToInt (proc.value (P::transpose)), o = semis / 12;
        g.setFont (font (14, true));
        g.drawText (semis % 12 != 0 ? String (semis) + " st" : o > 0 ? "+" + String (o) : String (o), 54, 88, 52, 24, Justification::centred);

        paintDisplay (g, { 172, 22, 390, 96 });

        for (int i = 0; i < 5; ++i)
        {
            const auto b = sliders[i].getBounds().translated (-side, 0);
            g.setColour (ink);
            g.setFont (font (11, true));
            g.drawText (names[i], b.getX() - 2, 8, b.getWidth() + 4, 14, Justification::centred);
            g.setFont (font (11));
            g.drawText (sliders[i].getTextFromValue (sliders[i].getValue()), b.getX() - 2, 110, b.getWidth() + 4, 14, Justification::centred);
        }

        if (soundTab.getToggleState())
        {
            g.setColour (dim);
            g.setFont (font (11));
            g.drawText ("Fade", 502, 146, 40, 24, Justification::right);
            return;
        }
        g.setColour (print.withAlpha (0.12f));
        for (int c = 1; c < VoiceList::columns; ++c) g.fillRect (20 + c * 180 - 1, 186, 1, VoiceList::rows * VoiceList::rowH - 4);

        if (list.shown.empty())
        {
            const auto s = proc.getStatus();
            String t = "No voices match. Clear the search or pick another group.";
            if (list.all.empty())
                t = s == Peser::Status::loading ? "Reading the folder..."
                  : s == Peser::Status::empty ? "No sounds in that folder. Pick one that holds WAV, AIFF or FLAC files."
                  : s == Peser::Status::missing ? "The sample folder has moved. Click Choose folder to find it again."
                  : "Click Choose folder, or drop your sample folder here.";
            else if (family == 1 && search.isEmpty()) t = "No favourites yet. Click the star beside a voice to keep it here.";
            g.setColour (print);
            g.setFont (font (15));
            g.drawText (t, 20, 184, 900, 340, Justification::centred);
        }
    }

    void paintOverChildren (Graphics& g) override { g.drawImage (scuffs, getLocalBounds().toFloat()); }

    bool isInterestedInFileDrag (const StringArray& f) override { return f.size() == 1 && File (f[0]).isDirectory(); }
    void fileDragEnter (const StringArray&, int, int) override { dropping = true; repaint(); }
    void fileDragExit (const StringArray&) override { dropping = false; repaint(); }
    void filesDropped (const StringArray& f, int, int) override { dropping = false; open (File (f[0])); }

private:
    void paintDisplay (Graphics& g, Rectangle<int> r)
    {
        const auto f = r.toFloat();
        g.setColour (Colours::white.withAlpha (0.6f));
        g.fillRoundedRectangle (f.expanded (9).translated (0, 1.2f), 11);
        g.setColour (edge);
        g.fillRoundedRectangle (f.expanded (9), 11);
        g.setGradientFill (ColourGradient (lcd.darker (0.12f), 0, f.getY(), lcd.brighter (0.08f), 0, f.getBottom(), false));
        g.fillRoundedRectangle (f, 3);
        g.setColour (Colours::black.withAlpha (0.16f));
        g.fillRect (f.withHeight (3));
        const VoiceEntry* v = nullptr;
        for (auto& e : list.all) if (e.path == list.selected) v = &e;
        const int n = v != nullptr ? v->number : -1;
        int x = r.getX() + 16;
        if (n > 99) { digit (g, { (float) x, (float) r.getY() + 20, 28, 56 }, n / 100 % 10); x += 36; }
        digit (g, { (float) x, (float) r.getY() + 20, 28, 56 }, n < 0 ? -1 : n / 10 % 10);
        digit (g, { (float) x + 36, (float) r.getY() + 20, 28, 56 }, n < 0 ? -1 : n % 10);
        x += 84;
        const int w = r.getRight() - x - 10;
        g.setColour (ink);
        g.setFont (font (23, true));
        const auto s = proc.getStatus();
        g.drawFittedText (v != nullptr ? v->name : s == Peser::Status::loading ? "Loading" : "No voice", x, r.getY() + 18, w, 32, Justification::left, 1, 0.7f);
        g.setFont (font (13));
        String info = "Choose a sample folder to start";
        if (v != nullptr)
            info = s == Peser::Status::loading ? "Loading..." : s == Peser::Status::ready ? String (v->files.size()) + (v->files.size() == 1 ? " sample" : " samples") : "These files could not be opened";
        g.drawText (info, x, r.getY() + 54, w, 18, Justification::left);
    }

    void timerCallback() override
    {
        // light the keys that are sounding
        uint64 now = 0;
        for (int n = Keyboard::first; n <= Keyboard::last; ++n) if (proc.keys.isNoteOnForChannels (0xffff, n)) now |= (uint64) 1 << (n - Keyboard::first);
        if (now != lit) { lit = now; keyboard.repaint(); }
        const int o = roundToInt (proc.value (P::transpose));
        if (o != octave) { octave = o; repaint (20 + side, 66, 140, 50); }
        if (sound.isVisible()) { sound.update(); showModes(); }
    }

    void showPage()
    {
        const bool on = soundTab.getToggleState();
        for (auto* b : tabs) b->setVisible (! on);
        for (Component* c : std::initializer_list<Component*> { &search, &folder, &view }) c->setVisible (! on);
        for (auto* b : modes) b->setVisible (on);
        for (Component* c : std::initializer_list<Component*> { &sound, &fade, &reset }) c->setVisible (on);
        if (on) { sound.update(); showModes(); }
        repaint();
    }

    void showModes()
    {
        const int m = roundToInt (proc.value (P::mode)), l = roundToInt (proc.value (P::loop));
        const bool on[] = { m == 0, m == 1, l == 0, l == 1, l == 2, proc.value (P::reverse) > 0.5f };
        for (int i = 0; i < 6; ++i) modes[i]->setToggleState (on[i], dontSendNotification);
        for (int i = 2; i < 5; ++i) { modes[i]->setEnabled (m == 0); modes[i]->setAlpha (m == 0 ? 1.0f : 0.4f); }
        const bool manual = m == 0 && l == 2;
        fade.setEnabled (manual);
        fade.setAlpha (manual ? 1.0f : 0.4f);
    }

    void changeListenerCallback (ChangeBroadcaster*) override { refresh(); }

    void refresh()
    {
        list.all = proc.getVoices();
        list.favourites = proc.getFavourites();
        const String now = proc.getVoice();
        const bool moved = now != list.selected;
        list.selected = now;
        filter();
        if (const int i = list.selectedIndex(); moved && i >= 0)
        {
            const auto c = list.cell (i);
            if (c.getX() < view.getViewPositionX() || c.getRight() > view.getViewPositionX() + view.getWidth()) view.setViewPosition (c.getX(), 0);
        }
    }

    void filter()
    {
        const String text = search.getText().trim();
        list.shown.clear();
        for (int i = 0; i < (int) list.all.size(); ++i)
        {
            const auto& v = list.all[(size_t) i];
            if (family == 1 && ! list.favourites.contains (v.path)) continue;
            if (family > 1 && ! belongs (v.name, families[family].words)) continue;
            if (text.isNotEmpty() && ! v.name.containsIgnoreCase (text) && ! (String (v.number).paddedLeft ('0', 2) == text)) continue;
            list.shown.push_back (i);
        }
        list.hover = -1;
        layOutList();
        repaint();
    }

    void layOutList()
    {
        list.columnW = view.getWidth() / VoiceList::columns;
        const int cols = jmax (VoiceList::columns, ((int) list.shown.size() + VoiceList::rows - 1) / VoiceList::rows);
        list.setSize (cols * list.columnW, VoiceList::rows * VoiceList::rowH);
        list.repaint();
    }

    void shiftOctave (int by)
    {
        auto* p = proc.state.getParameter ("transpose");
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 ((float) jlimit (-48, 48, roundToInt (proc.value (P::transpose)) + by * 12)));
        p->endChangeGesture();
    }

    void chooseFolder()
    {
        chooser = std::make_unique<FileChooser> ("Choose your sample folder", proc.getLibrary());
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [this] (const FileChooser& c)
        {
            if (c.getResult().isDirectory()) open (c.getResult());
        });
    }

    void open (const File& f)
    {
        search.clear();
        tabs[0]->setToggleState (true, dontSendNotification);
        family = 0;
        proc.setLibrary (f);
    }

    static constexpr const char* ids[] = { "attack", "release", "tone", "velocity", "volume" };
    static constexpr const char* names[] = { "Attack", "Release", "Filter", "Velocity", "Volume" };
    const Rectangle<int> sliderArea { 620 + side, 4, 320, 126 };
    static constexpr int panel = 940;
    Image plastic, scuffs;

    Peser& proc;
    Look look;
    Slider sliders[5];
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> links[5];
    TextButton previous { "<" }, next { ">" }, octaveDown { "-" }, octaveUp { "+" }, folder { "Choose folder" },
               voicesTab { "Voices" }, soundTab { "Sound" }, reset { "Reset sound" };
    OwnedArray<TextButton> modes;
    Slider fade;
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> fadeLink;
    OwnedArray<TextButton> tabs;
    TextEditor search;
    VoiceList list;
    Viewport view;
    Keyboard keyboard;
    SoundPage sound;
    TooltipWindow tips { this };
    std::unique_ptr<FileChooser> chooser;
    uint64 lit = 0;
    int family = 0, octave = 99;
    bool dropping = false;
};

AudioProcessorEditor* Peser::createEditor() { return new Editor (*this); }
