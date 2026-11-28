#include "Exchange.h"
#include "Ui.h"

static const char* DECK[3] = { "LA VST", "LE FM-1", "MA BIBLIOTHEQUE" };
static const char* DSHORT[3] = { "VST", "FM-1", "BIBLIO" };
static const char* KIND[3] = { "KICKS", "PATTERNS", "TRACKS" };

ExchangeView::ExchangeView(LoafBreakerProcessor& p) : proc(p)
{
    setSize(1420, 708);
    libRoot().createDirectory();
    libSel = libRoot();
    refreshVst();
    scanLib();
}

juce::File ExchangeView::libRoot()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("LOAF BREAKER").getChildFile("Kicks");
}

void ExchangeView::scanLib()
{
    lib.clear();
    std::function<void(const juce::File&, int)> walk = [&](const juce::File& d, int depth) {
        auto dirs = d.findChildFiles(juce::File::findDirectories, false);
        auto files = d.findChildFiles(juce::File::findFiles, false, "*.lbkick");
        std::sort(dirs.begin(), dirs.end(), [](const juce::File& a, const juce::File& b) { return a.getFileName().compareIgnoreCase(b.getFileName()) < 0; });
        std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b) { return a.getFileName().compareIgnoreCase(b.getFileName()) < 0; });
        for (auto& f : files) lib.push_back({ f, false, depth });
        for (auto& s : dirs) { lib.push_back({ s, true, depth }); walk(s, depth + 1); }
    };
    walk(libRoot(), 0);
    for (auto& t : libTop) t = juce::jlimit(0, juce::jmax(0, (int) lib.size() - libRows()), t);
    if (src == D_LIB) sel.clear();
    repaint();
}

void ExchangeView::refreshVst()
{
    proc.listFm1(nullptr, vst);
    repaint();
}

// ------------------------------------------------------------------------------------------------- the model ---
int ExchangeView::count(int deck) const
{
    if (deck == D_LIB) return kind == 0 ? (int) lib.size() : 0;
    if (! deckReady(deck)) return 0;
    return kind == 0 ? 20 : kind == 1 ? 64 : 8;
}

juce::String ExchangeView::itemLabel(int i) const
{
    return kind == 0 ? "K" + juce::String(i + 1) : kind == 1 ? "P" + juce::String(i + 1) : "TRACK " + juce::String(i + 1);
}

juce::String ExchangeView::itemName(int deck, int i) const
{
    if (deck == D_LIB)
        return i >= 0 && i < (int) lib.size() ? lib[(size_t) i].file.getFileNameWithoutExtension() : juce::String();
    const auto& L = deck == D_FM1 ? fm1 : vst;
    if (kind == 0) return juce::String(L.kick[i]);
    if (kind == 1) return L.pat[i] == 2 ? "NOTES" : "VIDE";
    return L.trk[i] ? juce::String(L.trk[i]) + " ELEMENTS" : "VIDE";
}

const ExchangeView::Change* ExchangeView::changeAt(int to) const
{
    for (auto& c : cart)
        if (c.kind == kind && c.dst == dst && c.to == to) return &c;
    return nullptr;
}

void ExchangeView::place(const std::vector<int>& from, int to)
{
    if (src == dst) return;
    if (kind != 0 && (src == D_LIB || dst == D_LIB)) { say("La bibliotheque ne garde que des kicks."); return; }
    if (! deckReady(src) || ! deckReady(dst)) { say("Lis d'abord le FM-1 (ou ouvre une sauvegarde .bak)."); return; }
    int n = 0, t = to;
    for (int f : from) {
        if (src == D_LIB && (f < 0 || f >= (int) lib.size() || lib[(size_t) f].folder)) continue;
        Change c { kind, src, f, dst, -1, src == D_LIB ? lib[(size_t) f].file : juce::File(), itemName(src, f), {} };
        if (dst == D_LIB) {
            c.name = itemName(src, f) + " (" + DSHORT[src] + " K" + juce::String(f + 1) + ")";
            cart.push_back(c);
            n++;
            continue;
        }
        if (t < 0 || t >= count(dst)) break;
        cart.erase(std::remove_if(cart.begin(), cart.end(), [&](const Change& x) { return x.kind == kind && x.dst == dst && x.to == t; }), cart.end());
        c.to = t;
        c.was = itemName(dst, t);
        cart.push_back(c);
        n++;
        t++;
    }
    if (n)
        say(juce::String(n) + " element(s) prevu(s) vers " + DECK[dst] + ". Rien n'est ecrit avant APPLIQUER (clic droit sur une case rouge: annuler).");
    repaint();
}

void ExchangeView::hear(int deck, int i)
{
    juce::MemoryBlock b;
    if (deck == D_LIB) {
        if (i < 0 || i >= (int) lib.size() || lib[(size_t) i].folder || ! lib[(size_t) i].file.loadFileAsData(b)) return;
    } else
        b = proc.kickRead(deck == D_FM1 ? &fm1Img : nullptr, i);
    if (! b.getSize()) return;
    proc.kickHear(b);
    say("Ecoute: " + juce::String(DECK[deck]) + (deck == D_LIB ? juce::String(" ") : " K" + juce::String(i + 1) + " ") + itemName(deck, i));
}

// ------------------------------------------------------------------------------------------------ the layout ---
juce::Rectangle<float> ExchangeView::deckTab(int side, int d) const
{
    auto r = deckRect(side);
    return { r.getX() + 8.0f + d * 152.0f, r.getY() + 8.0f, 146.0f, 30.0f };
}
juce::Rectangle<float> ExchangeView::libBtn(int side, int i) const
{
    auto r = deckRect(side);
    return { r.getX() + 8.0f + i * 166.0f, r.getY() + 48.0f, 160.0f, 24.0f };
}
juce::Rectangle<float> ExchangeView::fm1Btn(int side, int i) const
{
    auto r = deckRect(side);
    return { r.getCentreX() - 160.0f + i * 166.0f, r.getCentreY() + 10.0f, 154.0f, 40.0f };
}
juce::Rectangle<float> ExchangeView::itemRect(int side, int i) const
{
    const auto r = deckRect(side);
    const int deck = side ? dst : src;
    const float x = r.getX() + 8.0f, top = r.getY() + 48.0f;
    if (deck == D_LIB) {
        const int row = i - libTop[side];
        if (row < 0 || row >= libRows() || i >= (int) lib.size()) return {};
        const float in = lib[(size_t) i].depth * 14.0f;
        return { x + in, top + 30.0f + row * 24.0f, 624.0f - in, 23.0f };
    }
    if (kind == 0) return { x, top + i * 25.0f, 624.0f, 24.0f };
    if (kind == 1) return { x + (i % 8) * 78.0f, top + (i / 8) * 62.0f, 74.0f, 58.0f };
    return { x, top + i * 62.0f, 624.0f, 58.0f };
}
int ExchangeView::itemAt(int side, juce::Point<float> p) const
{
    const int deck = side ? dst : src;
    if (deck == D_LIB) {
        for (int i = libTop[side]; i < libTop[side] + libRows() && i < count(D_LIB); ++i)
            if (itemRect(side, i).contains(p)) return i;
        return -1;
    }
    for (int i = 0; i < count(deck); ++i)
        if (itemRect(side, i).contains(p)) return i;
    return -1;
}

// ------------------------------------------------------------------------------------------------ the drawing ---
void ExchangeView::paint(juce::Graphics& g)
{
    const auto& sk = ui::cur();
    g.fillAll(sk.bg);
    g.setColour(sk.ink);
    g.setFont(ui::labelBold(26.0f));
    g.drawText("GESTION", 14, 12, 160, 34, juce::Justification::centredLeft);
    for (int k = 0; k < 3; ++k)
        ui::button(g, kindChip(k), KIND[k], kind == k, kindChip(k).contains(mouse), 14.0f);
    g.setColour(sk.dim);
    ui::fitText(g, haveFm1 ? (fm1FromFile ? juce::String("FM-1: UNE SAUVEGARDE .BAK OUVERTE") : juce::String("FM-1: LU EN USB"))
                           : juce::String("FM-1: PAS ENCORE LU"),
                { 500.0f, 14.0f, 480.0f, 30.0f }, ui::label(13.0f), juce::Justification::centredRight);
    ui::button(g, topBtn(0), haveFm1 && ! fm1FromFile ? "RELIRE LE FM-1 (USB)" : "LIRE LE FM-1 (USB)", false, topBtn(0).contains(mouse), 13.0f);
    ui::button(g, topBtn(1), "OUVRIR UN .BAK", false, topBtn(1).contains(mouse), 13.0f);

    for (int side = 0; side < 2; ++side) {
        const int deck = side ? dst : src;
        const auto dr = deckRect(side);
        ui::panel(g, dr);
        for (int d = 0; d < 3; ++d)
            ui::button(g, deckTab(side, d), DECK[d], d == deck, deckTab(side, d).contains(mouse), 13.0f);
        g.setColour(side ? sk.hot : sk.dim);
        g.setFont(ui::labelBold(13.0f));
        g.drawText(side ? "DESTINATION" : "SOURCE", (int) dr.getRight() - 170, (int) dr.getY() + 8, 160, 30, juce::Justification::centredRight);
        const auto inner = dr.withTrimmedTop(48.0f).reduced(8.0f, 0.0f);
        if (! deckReady(deck)) {
            g.setColour(sk.dim);
            g.setFont(ui::label(15.0f));
            ui::fitText(g, "Lis le FM-1 (branche en USB, a l'arret) ou ouvre une sauvegarde .bak.",
                        { dr.getX() + 20.0f, dr.getCentreY() - 40.0f, dr.getWidth() - 40.0f, 30.0f }, ui::label(15.0f));
            ui::button(g, fm1Btn(side, 0), "LIRE LE FM-1 (USB)", false, fm1Btn(side, 0).contains(mouse), 13.0f);
            ui::button(g, fm1Btn(side, 1), "OUVRIR UN .BAK", false, fm1Btn(side, 1).contains(mouse), 13.0f);
            continue;
        }
        if (deck == D_LIB && kind != 0) {
            g.setColour(sk.dim);
            g.setFont(ui::label(15.0f));
            g.drawText("La bibliotheque garde les kicks seulement: choisis KICKS en haut.", inner, juce::Justification::centred);
            continue;
        }
        if (deck == D_LIB) {
            ui::button(g, libBtn(side, 0), "NOUVEAU DOSSIER", false, libBtn(side, 0).contains(mouse), 12.0f);
            ui::button(g, libBtn(side, 1), "OUVRIR LE DOSSIER", false, libBtn(side, 1).contains(mouse), 12.0f);
            g.setColour(sk.dim);
            ui::fitText(g, "Les nouveaux vont dans: " + (libSel == libRoot() ? juce::String("(racine)") : libSel.getRelativePathFrom(libRoot())),
                        { dr.getX() + 344.0f, dr.getY() + 48.0f, 288.0f, 24.0f }, ui::label(12.0f), juce::Justification::centredRight);
            if (lib.empty()) {
                g.setFont(ui::label(14.0f));
                g.drawText(side ? "Vide: glisse ici des kicks de la VST ou du FM-1." : "Vide: tes kicks gardes arriveront ici.", inner, juce::Justification::centred);
            }
        }
        int pending = 0;
        for (auto& c : cart) if (side && c.dst == D_LIB && deck == D_LIB) pending++;
        if (pending) {
            g.setColour(sk.hot);
            ui::fitText(g, "+ " + juce::String(pending) + " KICK(S) A AJOUTER (APPLIQUER)", { dr.getX() + 8.0f, dr.getBottom() - 26.0f, 620.0f, 20.0f }, ui::labelBold(13.0f), juce::Justification::centredLeft);
        }
        const int n = count(deck);
        for (int i = deck == D_LIB ? libTop[side] : 0; i < n; ++i) {
            auto r = itemRect(side, i);
            if (r.isEmpty()) continue;
            if (deck == D_LIB && lib[(size_t) i].folder) {
                const bool cur = lib[(size_t) i].file == libSel;
                g.setColour(cur ? sk.accent : sk.dim);
                g.setFont(ui::labelBold(14.0f));
                g.drawText((cur ? "> " : "") + lib[(size_t) i].file.getFileName().toUpperCase() + "  /", r, juce::Justification::centredLeft);
                continue;
            }
            const Change* ch = side && deck != D_LIB ? changeAt(i) : nullptr;
            const bool on = ! side && sel.count(i), hov = r.contains(mouse) && ! dragging, over = dragging && side && r.contains(mouse);
            juce::Colour fill = on ? sk.accent : ch ? sk.hot.withAlpha(0.28f) : hov ? sk.panel2.brighter(0.08f) : sk.panel2;
            g.setColour(fill);
            g.fillRect(r);
            if (ch) { g.setColour(sk.hot); g.fillRect(r.withWidth(4.0f)); }
            if (over) { g.setColour(sk.ink); g.drawRect(r, 2.0f); }
            const juce::Colour ink = on ? sk.bg : sk.ink;
            const juce::String name = ch ? ch->name : itemName(deck, i);
            if (kind == 1 && deck != D_LIB) {        // a pattern: a tile, its number big, notes or empty under it
                g.setColour(ink);
                g.setFont(ui::value(18.0f));
                g.drawText("P" + juce::String(i + 1), r.withTrimmedBottom(r.getHeight() / 2.0f).translated(0.0f, 4.0f), juce::Justification::centred);
                g.setColour(on ? sk.bg : ch ? sk.hot : name == "VIDE" ? sk.dim : sk.ink);
                ui::fitText(g, ch ? juce::String("< ") + DSHORT[ch->src] + " P" + juce::String(ch->from + 1) : name,
                            r.withTrimmedTop(r.getHeight() / 2.0f).reduced(3.0f, 2.0f), ui::label(11.5f));
                continue;
            }
            float x = r.getX() + 6.0f;
            if (kind == 0) {
                ui::button(g, hearBtn(r), ">", false, hearBtn(r).contains(mouse), 12.0f);
                x = r.getX() + 30.0f;
            }
            if (deck != D_LIB) {
                g.setColour(on ? sk.bg : sk.dim);
                g.setFont(ui::value(14.0f));
                g.drawText(itemLabel(i), juce::Rectangle<float>(x, r.getY(), kind == 2 ? 80.0f : 40.0f, r.getHeight()), juce::Justification::centredLeft);
                x += kind == 2 ? 84.0f : 44.0f;
            }
            const auto& L = deck == D_FM1 ? fm1 : vst;
            const bool live = kind == 0 && deck != D_LIB && ! ch && L.kick_live == i;
            g.setColour(ink);
            ui::fitText(g, name + (live ? "  (EN JEU)" : ""), { x, r.getY(), ch ? 230.0f : r.getRight() - x - 6.0f, r.getHeight() }, ui::label(kind == 2 ? 16.0f : 14.0f), juce::Justification::centredLeft);
            if (ch) {
                g.setColour(sk.dim);
                ui::fitText(g, "remplace " + ch->was + "  (de " + DSHORT[ch->src] + (ch->src == D_LIB ? juce::String() : " " + itemLabel(ch->from)) + ")",
                            { x + 236.0f, r.getY(), r.getRight() - x - 242.0f, r.getHeight() }, ui::label(12.0f), juce::Justification::centredRight);
            }
        }
        if (deck == D_LIB && (int) lib.size() > libRows()) {
            g.setColour(sk.dim);
            ui::fitText(g, "molette: " + juce::String(libTop[side] + 1) + "-" + juce::String(juce::jmin((int) lib.size(), libTop[side] + libRows())) + " sur " + juce::String((int) lib.size()),
                        { dr.getRight() - 220.0f, dr.getBottom() - 26.0f, 210.0f, 20.0f }, ui::label(12.0f), juce::Justification::centredRight);
        }
    }
    // the middle: COPY, SWAP
    ui::button(g, copyBtn(), "COPIER  >", ! sel.empty(), copyBtn().contains(mouse), 16.0f);
    ui::button(g, swapBtn(), "<  INVERSER  >", false, swapBtn().contains(mouse), 12.0f);
    // the foot: what will change, the status, UNDO, APPLY
    const juce::Rectangle<float> foot(10.0f, 632.0f, 1010.0f, 66.0f);
    g.setColour(sk.panel);
    g.fillRect(foot);
    juce::String plan;
    for (size_t i = 0; i < cart.size() && i < 6; ++i) {
        const auto& c = cart[i];
        const juce::String lbl = (c.kind == 0 ? "K" : c.kind == 1 ? "P" : "TRACK ");
        plan << (i ? "   |   " : "") << c.name << "  >  " << DSHORT[c.dst] << (c.dst == D_LIB ? juce::String() : " " + lbl + juce::String(c.to + 1));
    }
    if (cart.size() > 6) plan << "   |   + " << juce::String((int) cart.size() - 6) << " autre(s)";
    g.setColour(cart.empty() ? sk.dim : sk.ink);
    ui::fitText(g, cart.empty() ? juce::String("Aucun changement prevu.") : juce::String((int) cart.size()) + " CHANGEMENT(S):  " + plan,
                foot.withHeight(30.0f).translated(10.0f, 4.0f).withWidth(foot.getWidth() - 20.0f), ui::labelBold(14.0f), juce::Justification::centredLeft);
    g.setColour(sk.dim);
    ui::fitText(g, status, foot.withTrimmedTop(32.0f).translated(10.0f, 0.0f).withWidth(foot.getWidth() - 20.0f).withHeight(28.0f), ui::label(13.0f), juce::Justification::centredLeft);
    ui::button(g, undoBtn(), "TOUT ANNULER", false, undoBtn().contains(mouse) && ! cart.empty(), 14.0f);
    ui::button(g, applyBtn(), cart.empty() ? juce::String("APPLIQUER") : "APPLIQUER (" + juce::String((int) cart.size()) + ")", ! cart.empty(), applyBtn().contains(mouse), 17.0f);
    // a drag: what is carried, under the hand
    if (dragging && dragFrom >= 0) {
        const int nsel = sel.count(dragFrom) ? (int) sel.size() : 1;
        const juce::String t = nsel > 1 ? juce::String(nsel) + " ELEMENTS" : itemName(src, dragFrom);
        juce::Rectangle<float> b(mouse.x + 12.0f, mouse.y + 6.0f, 200.0f, 26.0f);
        g.setColour(sk.accent);
        g.fillRect(b);
        g.setColour(sk.bg);
        ui::fitText(g, t, b.reduced(6.0f, 0.0f), ui::labelBold(14.0f), juce::Justification::centredLeft);
    }
}

// ------------------------------------------------------------------------------------------------- the mouse ---
void ExchangeView::mouseMove(const juce::MouseEvent& e) { mouse = e.position; repaint(); }

void ExchangeView::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    for (int side = 0; side < 2; ++side)
        if ((side ? dst : src) == D_LIB && deckRect(side).contains(e.position)) {
            libTop[side] = juce::jlimit(0, juce::jmax(0, (int) lib.size() - libRows()), libTop[side] + (w.deltaY < 0 ? 3 : -3));
            repaint();
        }
}

void ExchangeView::mouseDown(const juce::MouseEvent& e)
{
    const auto p = e.position;
    mouse = pressAt = p;
    dragFrom = -1;
    dragging = false;
    for (int k = 0; k < 3; ++k)
        if (kindChip(k).contains(p)) { kind = k; sel.clear(); repaint(); return; }
    if (topBtn(0).contains(p)) { readFm1(); return; }
    if (topBtn(1).contains(p)) { openBak(); return; }
    for (int side = 0; side < 2; ++side)
        for (int d = 0; d < 3; ++d)
            if (deckTab(side, d).contains(p)) {
                int& me = side ? dst : src;
                int& other = side ? src : dst;
                if (d == other) std::swap(me, other); else me = d;
                sel.clear();
                repaint();
                return;
            }
    if (copyBtn().contains(p)) {
        if (sel.empty()) { say("Selectionne d'abord a gauche (un clic par element)."); return; }
        const std::vector<int> v(sel.begin(), sel.end());
        if (src == D_LIB && dst != D_LIB) {   // (no number of its own: the first places nothing is planned for)
            int t = 0;
            for (int f : v) {
                while (t < count(dst) && changeAt(t)) t++;
                if (t >= count(dst)) break;
                place({ f }, t++);
            }
        } else if (dst == D_LIB)
            place(v, -1);
        else
            for (int f : v) place({ f }, f);
        sel.clear();
        repaint();
        return;
    }
    if (swapBtn().contains(p)) { std::swap(src, dst); sel.clear(); repaint(); return; }
    if (undoBtn().contains(p)) { cart.clear(); say("Plus rien de prevu."); return; }
    if (applyBtn().contains(p)) { apply(); return; }
    for (int side = 0; side < 2; ++side) {
        const int deck = side ? dst : src;
        if (! deckReady(deck)) {
            if (fm1Btn(side, 0).contains(p)) { readFm1(); return; }
            if (fm1Btn(side, 1).contains(p)) { openBak(); return; }
            continue;
        }
        if (deck == D_LIB && kind == 0) {
            if (libBtn(side, 0).contains(p)) { newFolder(); return; }
            if (libBtn(side, 1).contains(p)) { libSel.startAsProcess(); return; }
        }
        const int i = itemAt(side, p);
        if (i < 0) continue;
        if (deck == D_LIB && lib[(size_t) i].folder) {
            if (e.mods.isPopupMenu()) libMenu(lib[(size_t) i]);
            else { libSel = libSel == lib[(size_t) i].file ? libRoot() : lib[(size_t) i].file; repaint(); }
            return;
        }
        const Change* ch = side && deck != D_LIB ? changeAt(i) : nullptr;
        if (kind == 0 && hearBtn(itemRect(side, i)).contains(p)) {
            if (ch) hear(ch->src, ch->from); else hear(deck, i);
            return;
        }
        if (e.mods.isPopupMenu()) {
            if (ch) {
                const int to = ch->to;
                cart.erase(std::remove_if(cart.begin(), cart.end(), [&](const Change& x) { return x.kind == kind && x.dst == dst && x.to == to; }), cart.end());
                say(itemLabel(to) + " remis comme avant.");
            } else if (deck == D_LIB)
                libMenu(lib[(size_t) i]);
            return;
        }
        if (! side) {                    // the source: selected (or not), and maybe dragged
            if (sel.count(i)) sel.erase(i); else sel.insert(i);
            dragFrom = i;
            repaint();
            return;
        }
        if (! sel.empty()) {             // the destination clicked: the selection placed from there
            place(std::vector<int>(sel.begin(), sel.end()), deck == D_LIB ? -1 : i);
            sel.clear();
            repaint();
        } else
            say("Selectionne a gauche ce qui doit arriver ici, ou glisse-le directement.");
        return;
    }
}

void ExchangeView::mouseDrag(const juce::MouseEvent& e)
{
    mouse = e.position;
    if (dragFrom >= 0 && ! dragging && e.position.getDistanceFrom(pressAt) > 6.0f) {
        dragging = true;
        sel.insert(dragFrom);            // (what is carried stays selected, the press's toggle undone)
    }
    if (dragging) repaint();
}

void ExchangeView::mouseUp(const juce::MouseEvent& e)
{
    if (dragging && dragFrom >= 0) {
        std::vector<int> v;
        if (sel.count(dragFrom)) v.assign(sel.begin(), sel.end()); else v.push_back(dragFrom);
        if (dst == D_LIB && deckRect(1).contains(e.position))
            place(v, -1), sel.clear();
        else {
            const int i = itemAt(1, e.position);
            if (i >= 0) { place(v, i); sel.clear(); }
        }
    }
    dragging = false;
    dragFrom = -1;
    repaint();
}

void ExchangeView::mouseDoubleClick(const juce::MouseEvent& e)
{
    for (int side = 0; side < 2; ++side) {
        if ((side ? dst : src) != D_LIB) continue;
        const int i = itemAt(side, e.position);
        if (i < 0 || hearBtn(itemRect(side, i)).contains(e.position)) continue;
        const auto en = lib[(size_t) i];
        auto* w = new juce::AlertWindow("Renommer", en.file.getFileNameWithoutExtension(), juce::MessageBoxIconType::NoIcon);
        w->addTextEditor("n", en.file.getFileNameWithoutExtension());
        w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
        w->addButton("Annuler", 0);
        juce::Component::SafePointer<ExchangeView> self(this);
        w->enterModalState(true, juce::ModalCallbackFunction::create([self, w, en](int r) {
            if (! self || ! r) return;
            const auto n = juce::File::createLegalFileName(w->getTextEditorContents("n").trim());
            if (n.isEmpty()) return;
            en.file.moveFileTo(en.file.getSiblingFile(n + (en.folder ? "" : ".lbkick")));
            self->sel.clear();
            self->scanLib();
        }), true);
        return;
    }
}

// ------------------------------------------------------------------------------------------------ the library ---
void ExchangeView::newFolder()
{
    auto* w = new juce::AlertWindow("Nouveau dossier", "Son nom (dans " + (libSel == libRoot() ? juce::String("la bibliotheque") : libSel.getFileName()) + ")", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor("n", "");
    w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Annuler", 0);
    juce::Component::SafePointer<ExchangeView> self(this);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w](int r) {
        if (self && r) { auto d = self->libSel.getChildFile(juce::File::createLegalFileName(w->getTextEditorContents("n"))); d.createDirectory(); self->libSel = d; self->scanLib(); }
    }), true);
}

void ExchangeView::libMenu(const Entry& en)
{
    juce::PopupMenu m, to;
    m.addItem(1, "Renommer...");
    std::vector<juce::File> dirs { libRoot() };
    for (auto& x : lib) if (x.folder && x.file != en.file) dirs.push_back(x.file);
    for (size_t i = 0; i < dirs.size(); ++i) to.addItem(100 + (int) i, i == 0 ? juce::String("(racine)") : dirs[i].getRelativePathFrom(libRoot()));
    if (! en.folder) m.addSubMenu("Ranger dans", to);
    m.addItem(2, en.folder ? "Supprimer le dossier (vide)" : "Supprimer");
    juce::Component::SafePointer<ExchangeView> self(this);
    m.showMenuAsync(juce::PopupMenu::Options(), [self, en, dirs](int r) {
        if (! self || ! r) return;
        if (r == 1) {
            auto* w = new juce::AlertWindow("Renommer", en.file.getFileNameWithoutExtension(), juce::MessageBoxIconType::NoIcon);
            w->addTextEditor("n", en.file.getFileNameWithoutExtension());
            w->addButton("OK", 1, juce::KeyPress(juce::KeyPress::returnKey));
            w->addButton("Annuler", 0);
            w->enterModalState(true, juce::ModalCallbackFunction::create([self, w, en](int ok) {
                if (! self || ! ok) return;
                const auto n = juce::File::createLegalFileName(w->getTextEditorContents("n").trim());
                if (n.isNotEmpty()) en.file.moveFileTo(en.file.getSiblingFile(n + (en.folder ? "" : ".lbkick")));
                self->scanLib();
            }), true);
        } else if (r == 2) {
            if (en.folder) { if (! en.file.deleteFile()) self->say("Le dossier n'est pas vide."); }
            else en.file.moveToTrash() || en.file.deleteFile();
            self->scanLib();
        } else if (r >= 100) {
            en.file.moveFileTo(dirs[(size_t) (r - 100)].getChildFile(en.file.getFileName()));
            self->scanLib();
        }
    });
}

// ------------------------------------------------------------------------------------------- the FM-1's side ---
void ExchangeView::readFm1()
{
    if (proc.link.busy()) return;
    juce::Component::SafePointer<ExchangeView> self(this);
    say("Lecture du FM-1 (il doit etre a l'arret)...");
    proc.link.fetch([self](int pct, const juce::String& t) { if (self) self->say(pct >= 0 && pct < 100 ? t + " " + juce::String(pct) + "%" : t); },
                    [self](bool ok, const juce::String& t, const juce::MemoryBlock& img) {
                        if (! self) return;
                        if (! ok) { self->say(t); return; }
                        self->fm1Img = img;
                        self->haveFm1 = self->proc.listFm1(&self->fm1Img, self->fm1);
                        self->fm1FromFile = false;
                        self->cart.erase(std::remove_if(self->cart.begin(), self->cart.end(), [](const Change& c) { return c.src == D_FM1 || c.dst == D_FM1; }), self->cart.end());
                        self->say(self->haveFm1 ? "FM-1 lu. Ecoute ses kicks (>), glisse ce que tu veux d'un cote a l'autre." : "Sauvegarde illisible.");
                    });
}

void ExchangeView::openBak()
{
    chooser = std::make_unique<juce::FileChooser>("Une sauvegarde du FM-1", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.bak");
    juce::Component::SafePointer<ExchangeView> self(this);
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [self](const juce::FileChooser& fc) {
        auto f = fc.getResult();
        if (! self || f == juce::File()) return;
        juce::MemoryBlock img;
        if (! f.loadFileAsData(img)) { self->say("Lecture impossible."); return; }
        self->fm1Img = img;
        self->haveFm1 = self->proc.listFm1(&self->fm1Img, self->fm1);
        self->fm1FromFile = true;
        self->cart.erase(std::remove_if(self->cart.begin(), self->cart.end(), [](const Change& c) { return c.src == D_FM1 || c.dst == D_FM1; }), self->cart.end());
        self->say(self->haveFm1 ? "Sauvegarde ouverte: " + f.getFileName() + ". Le cote FM-1 est cette sauvegarde." : "Ce n'est pas une sauvegarde LOAF BREAKER.");
    });
}

void ExchangeView::writeFm1(std::function<void(bool)> done)
{
    juce::Component::SafePointer<ExchangeView> self(this);
    if (fm1FromFile) {
        chooser = std::make_unique<juce::FileChooser>("Enregistrer la sauvegarde",
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("LOAF BREAKER.bak"), "*.bak");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles, [self, done](const juce::FileChooser& fc) {
            auto f = fc.getResult();
            if (! self) return;
            const bool ok = f != juce::File() && f.replaceWithData(self->fm1Img.getData(), self->fm1Img.getSize());
            self->say(ok ? "Sauvegarde enregistree: " + f.getFileName() : juce::String("Sauvegarde pas enregistree."));
            done(ok);
        });
        return;
    }
    if (proc.link.busy()) { done(false); return; }
    say("Ecriture sur le FM-1: confirme sur la machine (SEL: oui)...");
    proc.link.send(fm1Img, [self](int pct, const juce::String& t) { if (self) self->say(pct >= 0 && pct < 100 ? t + " " + juce::String(pct) + "%" : t); },
                   [self, done](bool ok, const juce::String& t, const juce::MemoryBlock&) {
                       if (! self) return;
                       self->say(ok ? "Ecrit sur le FM-1: il redemarre avec. " + t : t);
                       done(ok);
                   });
}

// ------------------------------------------------------------------------------------------------- APPLIQUER ---
void ExchangeView::apply()
{
    if (cart.empty()) { say("Rien a appliquer: glisse d'abord un element de gauche sur une case de droite."); return; }
    int n = 0;
    juce::String err;
    // 1. into the library: each kick a file, named after it
    for (auto& c : cart) {
        if (c.dst != D_LIB) continue;
        auto b = proc.kickRead(c.src == D_FM1 ? &fm1Img : nullptr, c.from);
        if (! b.getSize()) continue;
        auto f = libSel.getNonexistentChildFile(juce::File::createLegalFileName(c.name), ".lbkick", true);
        if (f.replaceWithData(b.getData(), b.getSize())) n++;
    }
    // 2. into the FM-1's backup: the VST's as picks, the library's as kicks
    bool toFm1 = false;
    {
        std::vector<lb_pick_t> v;
        std::vector<juce::MemoryBlock> blobs;
        std::vector<uint8_t> to;
        for (auto& c : cart) {
            if (c.dst != D_FM1) continue;
            if (c.src == D_VST) v.push_back({ (uint8_t) c.kind, (uint8_t) c.from, (uint8_t) c.to, 0 });
            else if (c.src == D_LIB) {
                juce::MemoryBlock b;
                if (c.file.loadFileAsData(b)) { blobs.push_back(b); to.push_back((uint8_t) c.to); }
            }
        }
        if (! v.empty()) {
            juce::MemoryBlock out;
            juce::String rep;
            if (proc.putFm1(fm1Img, v, out, rep)) { fm1Img = out; n += (int) v.size(); toFm1 = true; }
            else err = "FM-1: " + rep;
        }
        if (! blobs.empty()) {
            if (proc.putKicksFm1(fm1Img, blobs, to)) { n += (int) blobs.size(); toFm1 = true; }
            else err = "FM-1 (bibliotheque): echec";
        }
    }
    // 3. into the VST: the FM-1's as picks, the library's as kicks
    bool toVst = false;
    {
        std::vector<lb_pick_t> v;
        std::vector<juce::MemoryBlock> blobs;
        std::vector<uint8_t> to;
        for (auto& c : cart) {
            if (c.dst != D_VST) continue;
            if (c.src == D_FM1) v.push_back({ (uint8_t) c.kind, (uint8_t) c.from, (uint8_t) c.to, 0 });
            else if (c.src == D_LIB) {
                juce::MemoryBlock b;
                if (c.file.loadFileAsData(b)) { blobs.push_back(b); to.push_back((uint8_t) c.to); }
            }
        }
        juce::String rep;
        if (! v.empty()) {
            if (proc.takeFm1(fm1Img, v, rep)) { n += (int) v.size(); toVst = true; }
            else err = "VST: " + rep;
        }
        if (! blobs.empty()) {
            if (proc.putKicksVst(blobs, to)) { n += (int) blobs.size(); toVst = true; }
            else err = "VST (bibliotheque): echec";
        }
    }
    cart.clear();
    sel.clear();
    scanLib();
    if (haveFm1) proc.listFm1(&fm1Img, fm1);
    juce::Component::SafePointer<ExchangeView> self(this);
    if (toVst) juce::Timer::callAfterDelay(700, [self] { if (self) self->refreshVst(); });
    const juce::String done = juce::String(n) + " element(s) mis en place." + (err.isNotEmpty() ? "  " + err : juce::String());
    if (! toFm1) { say(done); return; }
    say(done + " Ecriture du FM-1...");
    writeFm1([self, done](bool ok) {
        if (! self) return;
        if (! ok) self->say(done + " Le FM-1 n'a pas ete ecrit: relance APPLIQUER apres avoir relu le FM-1.");
    });
}
