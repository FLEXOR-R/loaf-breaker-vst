# LOAF BREAKER VST: notes for Claude sessions

FLEXOR's private plugin (24 Nov 2026: "transformer LOAF BREAKER en VST ... propre, pas dépendre d'un écran de 240x240,
un séquenceur plus grand, plus de possibilités"; private at first, public since: FLEXOR, 4 Dec 2026, "vst qui est publique";
README.md its public page, in English; since 30 Dec 2026 its pictures are the one window's, in docs/img, taken from the PUBLIC edition
by `LBWIN_SCALE=2 lbwin allscenes|alljobs DIR` (never the BLACK's: it may show FLEXOR's own settings), made 1600 wide and 256 colours; the site's vst page still shows the window of before; its banner the firmware README's own, linked from the firmware's loaf branch, docs/img/banner.png and
banner-light.png: 7 Dec 2026, FLEXOR: "exactement pareil que sur le GitHub du firmware", not the face and LOAF LORD
title in black boxes). Reply in French.

## THE CLEAR WINDOW (decided 1 Jan 2027; branch `one`): one screen a task
- FLEXOR, 1 Jan 2027: "Je change d'avis sur ONE VIEW : la fenêtre de la VST est trop chargée, je la veux beaucoup plus claire." "Quelqu'un qui ouvre la VST pour la première fois comprend quoi faire en 10 secondes, et fait un
  kick puis un pattern sans aide." Their format: "Un écran par tâche : KICK, DRUMS, BREAK, PATTERN, FM-1. Une seule chose en grand par écran"; always in the same place PLAY, the tempo, UNDO, MENU, and the pattern small at the foot;
  "Sept gros réglages au maximum par écran. Tout le reste à un clic, dans un panneau que j'ouvre et que je ferme moi-même"; "Un réglage qui ne sert pas à ce moment-là ne se montre pas"; "Gros textes, du vide entre les blocs, une
  seule couleur forte à la fois". What stays: the sound and the transfers, to the byte; no function lost; LOAF LORD, the skins, English, the two editions.
- Drawn first, at three levels, on the page « VST plus claire »; their boxes, 2 Jan 2027: **level 3 (« Plus complet ») for the five screens and the settings' panel**, VOLUME as the seventh dial, DROP "Sur PATTERN et sur les touches",
  the help line on at first, and all eight places (KEYS, FX, MIX at the foot; the library in ALL KICKS; the 64 patterns behind MORE; BRK SEQ in BREAK; the rest in MENU). "On va commencer comme ça et on va voir si on change plus tard."
- **Order, theirs**: "Construis un écran à la fois, KICK puis PATTERN d'abord. Après ces deux-là, donne-moi un TEST avec ses liens et attends mon retour avant de faire les autres. Garde la fenêtre actuelle disponible jusqu'à mon accord."
  KICK and PATTERN are built (2 Jan 2027). DRUMS, BREAK, FM-1, KEYS, FX, MIX, DROP's own page, ABOUT: not yet; `Window::today(what, f)` opens ONE VIEW on the thing asked, under a line that says so, with its way back. ONE VIEW whole is in
  MENU, and comes back from there; the setting kept is `oneClear` (`oneBefore`: the two windows of before).
- *Where*: win/Clear (the frame: top, foot, keyboard, files, menu), ClearParts (the measures `Measure`, the words, the dials, the panels), ClearKick + ClearKickSet (KICK, its eleven pages), ClearPattern + ClearPatternSet (PATTERN, THIS PATTERN's
  five pages, the 64). Namespace `win::clear`. Sizes come from `Measure::of(W, H)` alone. Colours: `hue(Role)`, not `col` (the break is green here, as drawn). The logic is ONE VIEW's own: Steps, Patterns, KickView (`calm`), LaneWave (`plain`).
- *Its checks*: `lbwin clear|clearset|clearpat` (pictures and states), `clearkick|clearpages|clearsteps|clearpanels` (every control under a real mouse, what the core has after, UNDO), `clearlook` (each word whole, in its place, readable:
  SKIN, SIZE, PNG=1), `clearsmall`, `clearfirst` (the first page, where each of its buttons leads, and every way out to the window of one view and back; SKIN); hands at random: `lbwin rough - SEED N MS daw,clear`.
- *Traps*: a picture of a check can be empty and its check green: look at one. An editor kept at 800 x 520 opened empty, ONE VIEW's too, since 29 Dec 2026: `setResizeLimits` gives the smallest size before `made` (Editor.cpp).
  A button whose click rebuilds its page goes only after its click (`dead`). `paintOverChildren` also covers the children: what must pass under the playhead is an `Overlay` of its own. A kick's picture differs from one opening to the next
  (ONE VIEW too): compare several of each.

## ONE VIEW, the one window (decided 28 Dec 2026; branch `one`, on GitHub `one-view`: built and tried there on the three systems, no draft; then `next` and `perso/custom`)
- FLEXOR: "tu peux lancer une maxi session refonte et amélioration du VST ... une VST pro et pensée intelligemment, le but sera de ne pas avoir une VST et une VST X, mais juste la VST principale, tout
  devra être fluide, autant pour faire avec une FM-1 que pour editer des kicks et préparer des patterns". Two windows were drawn and shown (page « Fenêtre du VST »), their answers: **ONE VIEW**; "Réglages à
  gauche, jouer à droite, comme aujourd'hui" (a key: left button its settings, right button it plays); "Libres, dans les deux sens" (an EQ's points); "Le dernier deux fois, marqué AUTO" (a chain of three).
- *The window*: one arrangement, nothing moves by itself: the list at the left; the picture, two rows of choices, the sheet of what is in hand; the patterns, the tools, the lanes; the 27 keys and DROP. A click on a name
  fills the three places. A fixed line says what is under the mouse, never a bubble. The wheel scrolls, never turns a value. The two windows of before stay behind MENU until FLEXOR's yes; the TRACKS arranger has no place in
  the new one, its data stays in projects and transfers.
- *Where*: plugin/Source/win/*.cpp, a part a file, each with its check in plugin/Test/Win*.cpp (`lbwin NAME DIR`: checks, and pictures in DIR); CMake takes both by itself. A part talks to the core through XModel alone. What stands behind
  has its own checks (`lbparts serve|host|daw|library|export|breaks`; `lblink BACKUP [live]`; core/wintest.c, piecetest.c, livetest.c with a seed): HostTable.h (the settings a DAW automates: **a name and a number in it are for ever once released**),
  Library, OwnBreaks and BreakCut (a WAV made a break), Exporter (WAV and MIDI dragged out), Fm1State, Fm1Ear (as on the FM-1), Fm1Live (LIVE), About.
- *A slice's name* is the one whose level acts on it, the snare first (`win::roleOf`); the FM-1's screen says K for a slice that is both.
- *The whole* is win/Main (what is in hand is one state every zone shows; MainMenu, Editor), its checks Test/WinAll.cpp: `lbwin allhands|alljobs|allscenes|allsizes|allgestures|allload|allopen|allundos|allnocore`; `lbwin all` plays the
  parts' alone. On GitHub's machines LBWIN_SLOW stretches what a check waits for, never what it measures.
- *A project* ends with pieces {tag, length, bytes} (ProjectPart.h: the DAW starts it, own breaks, chain marks); one it doesn't know is kept and written again. A project without the DAW's piece starts and follows as 0.9.138 did.
- *The plugin's own question to an FM-1* (who it is, every so often) keeps nobody waiting: what is asked meanwhile comes right after it (`Fm1Link::behind`).
- *Traps*: a hosted VST3's state is inside the host's own XML (`IComponent`): a bare project given to it is dropped without a word, which made every "same sound" proof before 29 Dec 2026 compare a new plugin with itself
  (lbrender now asks the project back; lot A redone so: the same to the sample). A VST3 shows some 2,080 MIDI parameters beside ours: name the ones to move. MSVC has no `ssize_t` and doesn't take Fm1Pretend.c (Fm1None.c there).
  A Mac paints the rectangle around all that changed unless JUCE_COREGRAPHICS_RENDER_WITH_MULTIPLE_PAINT_CALLS=1. PITCH, byte 6 of the settings, is 0 at every start: a backup taken in and out differs there, and in its sums.
- *Help* (29 Dec 2026): every setting has its own sentence, 64 characters at most, in win/Says.cpp (`says`: by address, knob and name; `settingSays`: an effect's too), checked by `lbwin sheets` and `lbwin tasks`; the core
  only has one for a page. Read the engine (firmware/app/dsp) before writing one: two of four said the contrary of what it does. An unheard setting's reason stands in the help line, never in its column's title.
- *A Mac and the checks' mouse*: JUCE asks the system which window is under a point, so a click below the Dock or off GitHub's small screen went nowhere (60 failures, none the window's): Test/WinMain.cpp `inFront` answers for the
  check's window, `ALONE` keeps the computer's own mouse out. Keys are written CMD there (`win::keyWords`); in a check use `commandModifier`. LBWIN_SLOW also stretches `Rig::run` from 40 ms up.
  A Mac window in the checks is deaf to its own mouse, and JUCE, which asks now and then where the arrow is and gives it to what is held, is told the check's place (WinMain.cpp `mouseAt`). `Stranger` says any other.
  LBWIN_SCALE=2: the pictures at double definition. `lbwin eyes [whole]`: every word and sign at every size, zoom and skin (CUT, CROSSED, PALE ...); `whole` takes 16 minutes.
  LBWIN_POINTER=1 (Linux): the screen's arrow follows the checks' mouse. `lbwin rough - SEED N MS`: hands at random. A check's own page is deleted on the message thread (`wins::Kept`, not `std::unique_ptr`), never on the check's.
- *A copy of the engine refused* (29 Dec 2026, Core.cpp `load`): with the machine very busy, a fresh copy of the core couldn't be opened, three times in a thousand or so, why is not known (7,200 bare dlopen in a program of its own: never): four copies are tried, a few ms apart, then the system's own words are said. `Core::refuse` plays it (`lbwin nodisk`).
- *Lists* (29 Dec 2026, win/Menu.cpp `point`): a list that opens under the pointer at rest does nothing by itself: a branch opens once the pointer has gone 5 points from the click. A chain's acts begin from what the core has (`Patterns::byHand(true)`), not from what the window shows.
- *VERSION 46* (31 Dec 2026, firmware/ at 372f7a78, nothing to change here): the kick a drop brings, VARY's too, stays through STOP and PLAY until it is changed; both VARY settings turned OFF take it back.
- *The firmware's VERSION 45 inside* (31 Dec 2026, firmware/ at ee587f54, LB_ABI 40; VERSION 44 the day before: a drop's EFFECT, TAKES for GATE, DUB, REVERSE, FREEZE, HALF SPEED, RANDOM, win/Live.cpp `drumsToo`). A drop's choices are ten lists of boxes
  (`LB_DR_*`: ROLL SWEEP GAP PATTERN KICK BREAK EFFECT IN GAP ENTRY, and DROPS, which of the eight): one lit, always it; several, one of them each time, RANDOM / IN TURN / AGAIN. `lb_drop_t` says for each how many, known or not, its
  word; `lb_drop_list` its boxes, `lb_drop_do` puts one in, out, alone, takes a drop in hand without touching what comes by chance. The panel: BUILD, EFFECT, LANDS, CHANCE (win/Drops.cpp `Boxes`; the list is the machine's own,
  address {3, 8, 11} knob 0). DropBank reads the eight and takes one by that door, no longer by the machine's page and PRESETS.
  *A drop's BREAK by chance*: a box is a bit, 29 at most, and the library has 134: the firmware's VST-only table `kfxm.rtb` (which break each box is, the eight drops together) and `kfxm.rtd` (those an untouched RANDOM draws: the FM-1's own),
  made by fm1sync.c `sy_boxes`. An FM-1's save in: the table is its breaks in their order, its bits untouched; out: `sy_dx`, by the breaks' names, the nearest for one it hasn't. A new break takes a free place, else one no drop has lit
  (lbwin.c `rt_room`). Without `kfxm.rtb` in the firmware (ee587f54 and later) the core does not compile.
  *OBJ_DX* is 1272 bytes on 1.0.1, 1344 with VERSION 44's, 1848 with VERSION 45's: an export gives an FM-1 the length of its own save, or what is really used when that is longer (fm1sync.c `sy_dx_end`), and the exchange says what isn't kept
  there (Fm1Desk `itsAge`, on 1.0.1 and before). A shorter one coming in is filled with zeros before it is compared or put (lbitem.c, lbfm1.c). What came last (`last`), what VARY drew (`dv`), the drop in hand: never a difference.
- *Names of the firmware's that Windows has too* (31 Dec 2026): its `WORD` (ui/drop2.c) is renamed for Windows alone, lbcore.c. Linux builds and tries nothing of that: after a new pin, `LB_BIGX=0 sh core/build_core.sh /tmp/lbcore.dll x86_64-w64-mingw32-gcc` before a push.
- *Where the machine is said to be slow* (LBWIN_SLOW > 1) `val` in WinCurves reads a value once it stands still a quarter of a second.
- *LIVE and an FM-1 that answers late* (29 Dec 2026, `Fm1Link::inTurn`): the FM-1 answers in order. A question without its answer in 0.7 s has INFO asked after it: its own answer first, it was only late; INFO's first, it was never heard; neither in 2.1 s, it is gone. A late answer was the next question's before ("doesn't have the same knobs", a knob said apart). lblink's `M.late`. The KICK EQ's eight values may be one 65535th apart (a detent at a time here, all at once there): not heard.
- *LIVE, a knob being mended when the hand goes on* (29 Dec 2026, `Fm1Live::next`): its page is looked at again after (it was forgotten, "PARTED" for good). Seen on GitHub's slow Macs, 5 of 105 runs; lblink does it on purpose now.
- *LIVE, the band in hand on the FM-1* (29 Dec 2026): MID TYPE's knobs take MID EQ's band with them, also when one is put right there (`bandAt` cleared then too), and an answer that comes from another band than asked is never compared: both bands are looked at again. Before, a turn went to another band's DB there, never looked at again ("PARTED AT MID EQ DB", 1 of 84 runs left on GitHub's Macs).
- *An FM-1 on a firmware newer than the plugin's* (30 Dec 2026, core/fm1sync.c `sy_more`, `sy_dbrk`): what it has added at the end of an object goes back to it as it was, and a drop's break RANDOM (0xFE, the firmware's VERSION 43) isn't a break's number. Before, a whole save from here lost DROP's EFFECT, BANK, VARY and made RANDOM break 1; a kick or a pattern sent lost nothing. coretest checks it.
- *KICK KEYS in an FM-1's save* (30 Dec 2026, core/fm1sync.c, lb_fm1_export_for): the table is whole when the FM-1's own is, or when a bank or the mode was chosen; cut, `kkb_tag` is 0 (it said four banks were there, cut off: the FM-1 had them empty). Its mode is read with or without banks. The FM-1 makes the banks itself as it starts: `it_load` (lbitem.c) takes a save without them as one that has them as BASE, or every sending ended in "this is not what was sent" (caught by lbwin fm1 and link). The pretended FM-1 (Fm1Pretend.c `start`) now lengthens OBJ_KX2 as the real one does, not OBJ_DX; lbwin link compares with `same()`: to the byte but for those banks when one side has them and the other not.
- *A setting pulled before its list is there* (30 Dec 2026, win/Controls.cpp `Control::pull`): the values of a setting are asked of the core when they are first needed; on a slow computer they can come while the hand is already pulling it, the engine not there yet, and the hand began again from the old value (HARM's 4TH at -20% on GitHub's Mac). It now goes on from what the hand took, all of its way. WinLook `tardy`.
- *The checks wait until a change is seen* (30 Dec 2026, Fm1State `caughtUp`, Test/WinFm1.h `rest`): at rest the window looks for what has changed five times a second, the FM-1's sign four. `still()` says only that nothing is being worked out, true too before the change is seen: on GitHub's Mac a check clicked where the button wasn't yet ("it plays: 1"). After a change made by a check, wait for `caughtUp()`, not `still()`.
- *Turns waiting for the audio thread* (29 Dec 2026, `XOrders::add`): a knob's turns are merged while they wait, but those one way and those back stay two orders: -60 then +9 is not -51 past an end (`lbparts serve`). In lblink, `landed()` before a value is read: a Mac of GitHub's had it later than 20 ms, and the check, not LIVE, was wrong.
- *What is in hand isn't a change* (29 Dec 2026, lbitem.c it_load): the kick, the pattern, the chain on the wheel, and a BRK SEQ with LINK PATTERN aren't compared with the FM-1's (a click on P2 said TEMPO AND SETTINGS weren't
  the same); they still go across with the settings. With LINK FREE the BRK SEQ is a choice, compared. A list read before a turn can hold a value that a knob no longer reaches (its steps depend on where it stands).
- *Commits here*: never `git commit -a` in a worktree whose `firmware` is a link: it commits the link in place of the submodule. `git add plugin core ...`, then `git ls-tree HEAD firmware` = `160000 commit`.
- *A check that turns the core behind the window's back* waits until the window shows it: asked for the value it still shows, XModel::set has nothing to do.
- *Before a release, FLEXOR's to settle*: JUCE's licence (no LICENSE file here yet), the support address (About.h, empty: hidden), the lettering's font, the 60 names above.

## The commercial-grade VST, in lots (28 Dec 2026; branches `next` and `perso/custom`, drafts)

FLEXOR: "EXTRA Objectif : faire de LOAF BREAKER VST un plugin de niveau commercial, en t'inspirant des meilleurs plugins existants sans en copier aucun." RULE 1: "la VST et la FM-1 sonnent pareil. Rien ne
change le son du moteur ni ce qu'un transfert transporte". One lot at a time, a TEST after each, then their word: "Attends mon retour avant le lot suivant". A reliability, B the window, C presets, D the DAW, E the
FM-1's link, F installers. After each: coretest, lbtest, pluginval, pictures before and after, the CPU, the same sound proven. Nothing public before "publie"; the firmware, VST-X and the site aren't touched for it.

Their answers (their page « Audit du VST »): all fifteen ideas and the three nobody else can do; first "Lot A, plus l'image du kick, le petit écran et COPY"; "Une seule [fenêtre], sur la base du mode X, choisie sur
images" (lot B: pictures to pick from first, the old window stays until their yes); what counts most: "Préparer des kicks et des patterns pour la FM-1"; the slices' roles right in new projects, old ones left as they
sound; the TRACKS arranger out of the window (lot B; what a saved project holds of it kept); no paid signing; free, with a support link.

**Lot A, done:**
- **Two cores**: the one that plays, and a second copy of the same library never heard (core/lbtwin.c, plugin/Source/Silent.cpp). The first gives a copy of its variables (30 a second while a window is open, and around each
  gesture); lists, pictures, the kick to listen to, the saved project and the history are worked out in the second, on a thread of their own. The locks, in this order: twinLock, histLock, jobLock, lock. No second copy
  (it didn't load, or its bounds weren't found): all in place as before (twinState 2).
- **UNDO, REDO, A | B, A > B** in the top bar of both windows (HistBar.h; Ctrl+Z, Ctrl+Shift+Z, Ctrl+Y): everything a project keeps, each step with its name, put back while it plays (`lb_state_*`, core/lbstate.c). A
  step is a gesture: closed 0.45 s after its last command, unless a key is held. The history and B aren't saved in the project.
- **The slices' roles** (`lb_roles`): a new project has the FM-1's own; one saved before (no "LBX1" at its end) keeps those it was heard with; a whole FM-1 brought in, the FM-1's; the BLACK always the FM-1's.
- **The pages' pictures** (a kick's, a drum's hit; another break's strip): the FM-1 works them out a slice a frame by the clock, which stands still during a frame here, so whole in one, 3 to 8 ms on the audio
  thread. Now between the frames, a few slices a millisecond (lbcore.c `lb_pic_go`, `lb_ms`), and not at all while nobody looks at the FM-1's screen (`lb_eyes`). A page's new picture made that way in the firmware: cut it here too.
- **An FM-1's save in, then out, is the same to the byte** (lbsafe looks at it, stopped and playing): how loud AUTO GAIN heard each kick is no setting (set2.kps old[3], old[5], written
  by whoever plays it): the FM-1's own go back to it for a kick that is still its (fm1sync.c `sy_heard`), and a state put in doesn't mark its kick to be heard again (lbstate.c `lb_state_put`).
- **The name in LOAF LORD's own letters** (28 Dec 2026, FLEXOR: "Mets le nouveau lettrage dans le VST aussi"), in both windows, in the skin's colour: Ui.cpp `ui::name`, Resources/loafbreaker_name.png, the shape
  of the firmware's app/site/img/lb_title.png (tools/make_lettering.py there: the recipe). The font's file never comes in (personal use alone; its licence before a release is FLEXOR's to settle). The FM-1's
  start screen has it too: the firmware pinned at 4cbee1f7 (VERSION 40: its screen alone changed).
- The kick's picture is drawn again when what it shows changes; the FM-1's screen is off until asked for (F9, MENU); P1 to P64 in two rows, COPY, PASTE and CLEAR beside them.
- *A trap*: gcc drops a write to a static that nobody takes the address of when the bytes are then copied over by hand (the silent core made its 4 MB scratch again at every copy, 35 MB a second): `SNAP_BAR()` around each such
  copy (lbsnap.c, lbtwin.c); twintest looks at it.
- *Addresses in what is handed over* (29 Dec 2026): lbtwin.c moves every word that looks like an address of the first library; what the player saves is left out (lbstate.c `tw_plain`: a new object of settings goes in that list). On a Mac four settings and a 1 were such an address and KICK 18 and 19 were spoilt, one opening in six.
- *A knob whose name changes in its travel* (END: AIR, then ms) keeps its list while a hand is on it (XModel.cpp `settings`).

**The FM-1's exchange, done again** (28 Dec 2026; what lot A's users would have met: a send that works told as a failure, a plan forgotten, no copy of the machine kept):
- `Fm1Desk` (one a processor, no window): the FM-1 as last read, the plan, and their carrying out; the manager (Exchange.cpp), the MENU and the bar across the window's foot (`MsgBar.h`: every word of an exchange, how far it
  is, CANCEL) only show it. Shut the window or the manager in the middle: it goes on, and is there when opened again.
- *Its rules*: the FM-1 is read again just before it is written, only what is planned changes in it, and a place somebody changed on it since stops it all, named; nothing is said done that was not read back once it has
  restarted; refused, lost or stopped, nothing has changed anywhere and the plan is still there; what comes from the FM-1 is what was heard when it was picked.
- *Every FM-1 read is kept*: Documents/LOAF BREAKER/Backups, dated, none when it is what the last one has; MENU, FM-1 machine, "Put back what the FM-1 had" sends one back as it is.
- An FM-1 sent everything keeps what nobody sets here (fm1sync.c `sy_marks`): SYNC (the plugin follows the DAW with that very setting), where its tutorial is, WHAT'S NEW seen; and how loud AUTO GAIN heard its own kicks.
- `lb_fm1_diff` (core/lbitem.c): two backups compared piece by piece, what an FM-1 changes by itself at a restart aside (measured on the firmware's own host build: PITCH 0, two objects longer, its breaks' names).
- After a transfer cut in the middle the FM-1 waits for its piece, then for an answer to its "failed": half a minute deaf. The link gives it an empty piece, it stops at once, nothing changed (`Fm1Link::letGo`).
- **`lblink FM1.bak`** (plugin/Test/LinkTest.cpp; not on Windows: gcc's C): the plugin's own link and desk against a pretended FM-1 made of the machine's real transfer code (storage.c, ota.c, backup.c, Fm1Pretend.c), cable
  pulled out, pieces lost, port taken, power gone, HOME, nobody, playing, changed since; `lblink FM1.bak pics DIR`: the windows during it. **Never tried on a real FM-1**: the first thing to do, with a backup made on the site first.

**Working with the real FM-1** (28 Dec 2026; no window yet: the one window shows them; all the message thread's but where said):
- `Fm1State` (`proc.fm1State`, "LBF1" in a project): where it is, what differs from it since the last exchange, the one useful thing to do; asked for when it appears, never read by itself (a stopped one saves when it is read).
- `Fm1Desk::prepare` then `go`: the shortest ways, their lists first; `sides`, `chosen`, `hear`: kick by kick, pattern by pattern, piece by piece (LB_PIECE_*), here, the last exchange, there. Only what is picked goes; EFFECTS 2's settings
  go with the KEYS piece (they live in kx2.wk).
- `Fm1Ear` (`proc.fm1Ear`): AS ON THE FM-1: a third core with the FM-1's own breaks alone, made and played ahead on a thread, put in at the loop's start, crossed at the half loops in 2 ms; never in a bounce.
- `Fm1Live` (`proc.fm1Live`): LIVE: the detents the core counts (`lb_x_runs`, core/lbfm1.c, said as ED_KNOB can: a band of MID TYPE is a knob of its page, an EQ's c its band, K4 BAND left out) go to the same knob there, one question
  at a time, added up; a hand at rest, names and values compared; what the FM-1 held back (0.3 s at OFF, at 40 HZ) gets there by the list of its values. Knobs go by steps: a value between two of them (a preset's) is not reached: said.
  UNDO and REDO follow; MAKE, DICE, presets don't. It starts only on the same version's knobs and the same kick to the byte. An EQ's BAND, an effect's wheel, MID TYPE's bands: a message a detent, never added up.
- Tests: `lblink BAK` (all but LIVE), `lblink BAK live` (a thousand turns, then the kick to the byte), `lblink BAK ears`; core/livetest.c the same in C on two cores (seconds; Windows too).

*Two rules it cost a day to learn*: a function of lbcore.h must be DEFINED after `#include "lbcore.h"` (clang keeps it hidden otherwise, and the Mac's plugin has no core at all: build_core.sh now looks for every name); and a
save of before 1.0.0 comes out as 1.0.0 makes it (ARP's three old effects), so byte for byte is only for today's (core/fm1_full.bak).

**Installed like a product** (28 Dec 2026, lot F; `dist/`; FLEXOR: "Non, sans signature", "Gratuit, avec un soutien libre"):
- *Its number, said once*: `-DLB_VERSION=0.9.139` or `0.9.139-test175` (CMakeLists.txt; by hand, VERSION's and DEV): the bundles, what a DAW shows, the installers, ABOUT (it was 0.1.0 everywhere before).
  ABOUT's texts, links and licences are data (`Source/About.h`); the support link shows nothing while `support` is empty: FLEXOR gives the address.
- *Licences*: `dist/third_party.py JUCE_DIR` makes THIRD-PARTY.txt from the texts JUCE, the firmware and MinGW ship; `--check` in the Linux job: JUCE or the firmware changed, make it again.
- *Windows* (`dist/windows/setup.iss`, Inno Setup 6.7): never change its two GUIDs (an update finds the older one by them). For everybody by default: a DAW may not read the per-user folder. An older copy, in the VST3
  folder or one folder down, is renamed, then deleted once the new one is in, or put back. A DAW is never closed. `try.sh` is the workflow's check; it ran whole under wine 9 with the real Inno (40 checks).
- *Mac* (`dist/mac/make_pkg.sh`): never change the package ids. `try.sh` without a word tries its scripts on a folder that plays the disk, anywhere; with a package, for real, on the workflow's Mac.
- The scripts that delete can only name our own bundles (`older`, `off`): keep it so, they run as an administrator on players' machines.
- *Nothing asked for beside it*: MSVC's runtime is inside (`CMAKE_MSVC_RUNTIME_LIBRARY`), `dist/windows/needs.py` reads each binary's imports.
- *A CLAP*: `-DLB_CLAP=ON`, off, in no package (clap-juce-extensions, MIT, pinned; JUCE 9.0.6 as it is). `lbclap VST3 CLAP`: the same 71 settings (a VST3 id is the CLAP's without its top bit), one's project opened
  by the other. To ship it: its own folder in CLAP/ with the core and the bank beside the .clap, its licences in third_party.py, a line in both installers. clap-validator 0.4.1: 30 passed, 3 failed for
  settings that no project keeps (FX n AMOUNT of an empty slot, DROP): the processor's own, not the CLAP's.
- *Never run yet*: the installer steps on GitHub's Windows and Mac, a real PC, a real Mac.

**The net** (build.yml; all of it stops the build): coretest; `lblink` (above); `twintest` (core/twintest.c: the silent core against the playing one, a thousand comparisons a seed); lbtest; `lbsafe SEED GESTURES` (plugin/Test/SafeTest.cpp:
random gestures undone and done again byte for byte, projects saved and opened as it plays, two instances, both windows); pluginval at level 10 with the window (5 without it before); Steinberg's validator, `-e` (Linux).
`lbrender PLUGIN PROJECT OUT` (RenderTest.cpp) renders a project the same way each time: two builds compared sample for sample. pluginval itself falls about once in thirty on Linux as a window shuts: a handler of its
own JUCE (8.0.3) called after it is gone, which JUCE has repaired since; the workflow starts it again only when the kernel says it fell in its own code.

**Measured on Linux**, at 64 frames (1.45 ms a block): every page, knob and key for 28 s with the window open: before, 257 blocks late, the worst 13.3 ms; now none, the worst 0.7 to 0.85 ms. Fourteen projects rendered
before and after, four of them again on the last build: not one sample differs. Validator 537 of 537 (one failed before). *Not tried*: a DAW, Windows and a Mac by hand, a real FM-1.

## Two editions, at the firmware's VERSION 39 (28 Dec 2026; branches `next` and `perso/custom`, a draft each, nothing released)

FLEXOR: "je veux une version de la VST aussi avancée que notre avancée actuelle (elle devra fonctionner coompletement avec ma custom)". One code, two plugins:

- **LOAF BREAKER**, everybody's, on `next`: the public firmware of VERSION 39. **LOAF BREAKER BLACK**, FLEXOR's own, the same commit pushed on `perso/custom`: what the CUSTOM BLACK has more (EFFECTS 2, the
  black keys' fourth row SEL + REC, KIL's kick keys silent, HQ 2X and the kick's stages on or off in KICK › PRESET › MORE › SYSTEM, MY KEYS always there). The core's switch: LB_BIGX=1 (firmware's lb_custom.h; `LB_BIGX=1 core/build_core.sh`), the plugin's: `-DLB_OWN=ON` (its name, code Lbbk: beside the
  public one in a DAW, its projects its own). build.yml sets both by the branch. **perso/custom never goes on main nor release**; no kick nor setting of FLEXOR's in it (it takes them from the FM-1).
- Each of the two branches makes a **draft** release at each push (Windows, then Mac): only the repository's owner sees it. main and release as before.
- **Saves**: fm1sync.c knows which FM-1 a backup is from (`lb_fm1_edition`: 1 public, 2 BLACK, by set2's un_base) and has each one's six breaks; `lb_fm1_export_for(the FM-1's own image, ..)` writes with that machine's numbers: the
  window's SEND reads the FM-1 first (fm1Action 201). kfxm's tail (MY KEYS, the fourth row, EFFECTS 2) and EFFECTS 2's row of kx2 go both ways; a row for a break the VST hasn't is kept as it came. The public core keeps what the BLACK has
  more without showing it (coretest: every byte back). FLEXOR's own FM-1's save, in and out: every byte it uses comes back but the numbers of breaks that save no longer names, which become the first.
- **The drums' BREAK hits** (a snare or a hat out of a break): the breaks here are at 44.1 kHz, the FM-1's at 22: heard at half rate (`brk_roles_half`) so that "SN 3" is the same slice on both: 8 slices of 2,144 differ in one bit of role.
- ABI 33 (35 since the lot A above): `lb_view` 1 has four rows, 0x202 EFFECTS and 0x102 EFFECTS 2 whatever page is shown; `lb_view_edit` 2 op 2 presses effect 0..31. Mode X: drums' address 13 BREAK, page 9 EFFECTS 2; the drums' parts were named one off since BREAK came.
- Mended on the way, in 0.9.138 too: the core's temporary copy was named by the time and a count, the same in two programs started in one millisecond (one crashed, or took the other's core): a name of its own now (Core.cpp).
- Measured on Linux: an old project (fm1_full.bak) played by the core of 0.9.138 and by both new ones, sample for sample the same (main and the three outputs; nothing held, and FN 0 3 6 7 9 held). Not heard on an FM-1 nor in a DAW.

- `firmware/`: FLEXOR-R/loaf-breaker (public, branch dev) as a submodule, with its `base` (fm1-base); never edit it
  here: firmware changes go to that repository (its own CLAUDE.md rules), then this submodule is moved on.
- `core/`: the firmware as a library, `lbcore.c` (fm1-base's host/rfm1.c, the host simulator embeddable, compiled
  natively + the C API of `lbcore.h`); `build_core.sh OUT [CC]` (liblbcore.so; lbcore.dll with x86_64-w64-mingw32-gcc:
  depends on KERNEL32 and msvcrt only). Needs the firmware's generated headers: `(cd firmware && ./build.sh --host)`.
  The first start's mode question is answered EXPERT (lb_ms); the start screen run silently by lb_init(5000).
- LB_BIG (24 Nov 2026, FLEXOR: "casser tout ce qui limite techniquement la version fm1 ... tout ce qui est une limite
  sur fm1 et pas sur pc doit être optimisé"): the core is built with -DLB_BIG=1, the firmware's switch for the PC
  (app.c, app.h; the FM-1 never has it, its image unchanged): the break bank a file (`core/build_bank.sh`:
  breaks.bank, every break of breaks.txt at 44.1 kHz 16-bit PCM, up to 192 of 23 s (128 until 15 Dec 2026); lb_bank before lb_init; the
  plugin's Core::bankFile, VST3 Contents/Resources), WK_NB 128 (each break's white keys and split; kx2 over four store
  objects), the dub line 2 s, the output 24-bit (lb_audio from sim_render). Next limits to lift (the plan): patterns
  all in RAM (no SAVE OR STOP), more kicks, a bigger drum kit, longer breaks and more bars, the player's breaks by
  drag and drop, then the PC interface.
- FM-1 link (24 Nov 2026, FLEXOR: "envoyer ce que j'ai fait sur le VST sur la machine ... un système de traduction et
  de synchronisation efficace qui lie les deux"): the firmware's backup and restore over USB (its fm1.toml backup =
  true, app.h APP_BACKUP_*: magic LBRK). `core/fm1sync.c` (in lbcore.c): lb_fm1_export (the VST's saved objects as an
  FM-1 backup image) and lb_fm1_import (one into the VST's store, then a fresh core): the breaks translated by name
  (one the FM-1 lacks: its break of the nearest tempo, reported; the FM-1's own breaks: the VST's first) in set.brk,
  set.drop_brk, steps.dm[d][2], steps.tb (pattern items), kx2.sp's B; kx2 (24 breaks on the FM-1, 128 here) rebuilt.
  `plugin/Source/Fm1Link.*`: fm1-base's backup protocol (tools/fm1_backup.py's) on the FM-1's MIDI port, its own
  thread; the window's FM-1 button: send, fetch, export / import a .bak. Tested: the VST's export restored in the
  host simulator (scenario restore), its backup imported back (the breaks and CHAOS as they were).
- `plugin/`: JUCE 9.0.6 (FetchContent, or -DJUCE_DIR=), VST3 + Standalone (AU on a Mac). `Core.cpp` loads a COPY of
  the core library per instance (a temporary file: the firmware's state is global, so each instance has its own;
  setStateInformation reboots a fresh copy). The audio thread runs the core: 44.1 kHz, a core millisecond each 44.1
  frames (lb_ms; its frame every 15 ms; with no audio device the Standalone runs it from idlePump, its buffers sized there), resampled to the host's rate (LagrangeInterpolator). The host's transport
  becomes the firmware's MIDI clock in (start at the next 4/4 bar, 24 ticks a beat, stop: hostClock), host MIDI goes in
  as USB-MIDI packets (48..63 slices, 36/38/39/42 drums). State: the firmware's flash image after lb_save (SAVE),
  gzipped, plus the parameters (volume, sync).
- The window (24 Nov 2026, FLEXOR: "une refonte complète ... changer complètement de style et de façon d'être
  contrôlée ... des contrôles contextuels qui affichent ce qu'ils modifient ... des catégories qui contiennent des
  onglets ... la waveform en permanence, des visuels"; the FM-1 link set aside, "laisse tomber la liaison"): drawn at
  1440 x 900, scaled to the window (PluginEditor.cpp Root). LOAF LORD's look (Ui.cpp: skins LOAF LORD black and bone,
  the default, BLOOD TOXIC ICE RUST PAPER; Barlow Condensed, OFL, in Resources/ (FLEXOR: "la police est illisible, ne pas mettre de
  police pixélisée": never a pixel font); the grain and halftone tile, the
  vignette; his face and gothic title, Resources/loaflord_*.png from FLEXOR's poster). Header (tempo, break, pattern,
  the FM-1's message, meters, MENU: skin, keyboard, the FM-1's screen on / off, the machine link), the categories
  (LIVE SOUNDS PATTERN SONG MIX EFFECTS ARP SYSTEM: the FM-1's page buttons), the page's tabs (a click: SELECT turned
  by the difference; SOUNDS: KICK DRUMS BREAK, SEL + EDIT until there: a press every 250 ms from the editor's timer, at
  most 4, since 27 Nov 2026: DRUMS to KICK takes two, the second used to wait for a model change that never came) and its part (< >: ALGORITHM), the break's
  waveform always (lb_wave: 1024 columns, peak and three bands; slices, playhead, 32 steps; a click plays a slice), the
  four knobs named as the page's (lb_model: knob_name / knob_value / foot_norm; SEL's when SHIFT is held), the FM-1's
  screen (optional), the output's scope, the 12 performance pads named as the layout's functions and the 16 slice
  pads, each with its key. The model: lbcore.c `lb_model`, the tabs and part noted as the firmware draws them
  (app/ui/main.c `lb_cap_tab` / `lb_cap_part`, LB_BIG only). KeyMap.cpp: every action a key, the settings' CLAVIER. The tempo (FLEXOR: "certaines commandes ... montent le BPM"): the header's
  number dragged or the wheel, TEMPO - / + (N, M), lb_tempo; SELECT never the tempo here (the firmware's LB_BIG: HOME's
  tabs, nothing elsewhere); SELECT, ALGORITHM and PRESET handed over a detent at a time (lbcore `lb_nav`: the pages
  move a tab a reading).
  Menus (24 Nov 2026, FLEXOR: "des vrais menus, pas juste quelque chose pour contrôler le petit aperçu ... l'aperçu dans
  un coin, régler sa taille"; "des crans plus ou moins rapprochés selon s'il y a 4 options ou 99 ... pas de potard qui
  tourne dans le vide"): the four knobs gone; every part of the tab shown at once, a card each (MenuContent), each
  setting drawn after the values it can take: 2 a switch, a few short ones buttons, names a list, amounts a slider with
  its ends (its steps' width after their count; double / right click: every value in a list). The core looks ahead
  through the firmware's own code: lbcore `lb_scan` (every part: ALGORITHM's round), `lb_options` (every value: the
  knob turned until it stops or comes round), `lb_set` (part p's knob k, n values on, the part shown back), the whole
  state kept and put back around them (core/lbsnap.c: the library's writable memory, ELF's RW segment past RELRO, PE's
  writable sections; ~1-5 ms a setting, one a frame on the audio thread: the processor's serveMenus). The FM-1's screen
  a floating window (moved by its bar, sized by its corner, kept: settings machineBox), MENU shows / hides it. Or a window of
  its own (25 Nov 2026, FLEXOR: "dans une fenêtre séparée"): MENU › Aperçu du FM-1, or the box's window icon;
  PluginEditor.cpp MachineWindow (a desktop window, native bar, square, its place kept: machineWin; settings machineSep;
  its keys go to the editor's; always on top while the VST's process is in front, FLEXOR: "qu'il reste toujours en
  premier plan par rapport a la vst": the editor's timer, juce::Process::isForegroundProcess; its close button hides it,
  F9 or MENU › Aperçu du FM-1 › Afficher brings it back). The mouse wheel never changes a menu's value (FLEXOR: "pas de modification des
  sliders avec la molette"); it scrolls the cards.
  The sequencer (FLEXOR: "il me faut un vrai séquenceur"): PATTERN's FULL / DRUMS tabs show SeqPanel: the 64 patterns,
  the break's 32 steps (each its slice's own waveform), KICK SN HH CP 16/32/64, click / drag to paint, the wheel (a
  break step's slice, a drum's HITS), the step's settings, the bar's and the lane's tools (lbcore `lb_seq`, `lb_step`:
  SEQ's own code and undo; `lb_patterns` the bank's pictures). core/coretest.c checks it all in CI (Linux, Windows).
  Skins (FLEXOR: "refais les équivalents des skins présents dans la machine ... même idée sur la façon que le skin a
  d'interagir avec les steps du séquenceur"): the VST's six, the FM-1's 24 (Ui.cpp FM1_RGB, the firmware's SKIN_RGB:
  its block the panels, its secondary the accent, its values the vivid one, its white), COMME LE FM-1 (lb_model.skin,
  SETUP's), PERSO (nine colours picked, settings skinPerso); the sequencer as the FM-1's SEQ: steps on in the accent,
  the lane edited vivid, the playhead white, HITS split, CHANCE the lower half dark, NUDGE a white mark, a note a white
  line. The header: LOAF BREAKER, BY FLEXOR (FLEXOR: "et c'est tout").
  The manager (MENU › GESTION; FLEXOR: "exporter ou importer des choses, patterns ou tracks ou kicks"; "écouter sur le
  PC les kicks de la machine ... les nommer et les ranger ... une gestion totale"): Exchange.cpp, three columns, the
  VST's 20 kicks / 64 patterns / 8 tracks, the library (each kick a .lbkick file, Documents/LOAF BREAKER/Kicks and its
  folders: renamed, moved, deleted), the FM-1's (its backup over USB, or a .bak); > hears a kick, ticks pick, sent or
  taken item by item, the rest of the other side byte for byte as it was. core/fm1sync.c: lb_fm1_list, lb_fm1_put /
  lb_fm1_take (picks: kind, from, to; on the objects' buffers, the firmware's structs: a kick memory across settings,
  steps, km2, klab, kfxm, kx2.m, the one playing in the settings' live fields; a pattern in its group's three objects,
  the group in RAM in OBJ_PAT / OBJ_STEP too, a group never saved made blank, its bars 3-4 in OBJ_DX; a track in
  pats.trk, steps.tb (its breaks translated), steps.tk), lb_kick_read / lb_fm1_put_kicks / lb_vst_put_kicks (blobs:
  "LBK1", size, the kick whole), lbcore.c lb_kick_render (the blob as the kick playing, stopped, one hit through the
  firmware's engine, the state put back: lbsnap). The image always every object in order (the FM-1 checks them all).
  Checked: a put restored in the firmware's host simulator, its backup again holds the picks (scratch test).
  Breaks (FLEXOR: "une playlist de break rangeable dans n'importe quel ordre et assignable à des touches next break et
  previous break en dessous du nom du break ... cliquer sur le nom du break ouvre une liste déroulante digeste avec
  des sous-menus ... les catégories de la page break du site"): core/build_bank.sh also writes breaks.index (NAME,
  CATEGORY as break_lib.py FOLDER, TITLE) beside the bank (Resources, the Standalone's folder); lbcore lb_break_name /
  lb_break_go (break_ask); the header's name a menu by category (MES BREAKS: the player's own), < PLAYLIST > under it;
  the playlist the project's (params.state "playlist", names); PlaylistEditor (drag to order). OFF zones: a long
  slider (> 12 values) with an OFF has it wider (14 % of its travel), shaded, filled from OFF; double click: OFF.
  The keyboard (FLEXOR: "se déplacer ... dans le séquenceur et appuyer sur entrée pour mettre une step ... tout
  mapper ... penser la VST comme un mini DAW"): KeyMap stores juce::KeyPress (modifiers) by context (0 everywhere,
  1 the grid, 2 the menus; settings "keys2"); Nav (F1-F8 domains, TAB tabs, CTRL+S/Z/C/V/B/P/G/K, F9), Seq (the grid's
  cursor, ENTER, DEL, ALT/SHIFT/CTRL+arrows its values, [ ] rotate: SeqPanel::command), Menu (MenuContent::command:
  a focus frame, LEFT/RIGHT the value).
  The arranger (FLEXOR: "penser la VST comme un mini DAW"): SONG › TRACKS shows SongPanel above the menus: the 8 tracks
  on a timeline, each item a block as long as it plays (loops x the pattern's bars; a drop its build), drag to move,
  wheel its loops, double click its pattern, + to add (a pattern, DROP, GAP), > plays the track, its END (LOOP STOP
  HOLD), the item's inspector (pattern, loops, break, kick, << >>, duplicate, delete). As a piano roll (25 Nov 2026,
  FLEXOR: "gérer les patterns ici comme dans un piano roll ... les étendre, mettre entre d'autres"): a block's right
  edge stretched (its loops, 1..16), dragged between two others or onto another track (CTRL / ALT a copy; a hot
  marker where it lands), the palette above the tracks (a group of 16, DROP, GAP) dragged in place (a click: after the
  block picked), a right click to insert before / after, replace, loops, duplicate, delete; the lanes as tall as the
  room (laneH); the processor's mailbox a track each (trackOut[8], trackPending bits: a move writes two). lbcore lb_track / lb_track_write
  (the firmware's edx_track / edx_track_write: each item checked) / lb_track_play; the processor reads the tracks on the
  audio thread while shown (tracksWanted) and writes one through a mailbox (trackLock).
  Full screen (FLEXOR: "un mode fullscreen et borderless fullscreen"): MENU › Affichage, F11 / SHIFT+F11, ESC back
  (LBE::screenMode): the Standalone's kiosk mode, or its window without its bar at the monitor's size; in a DAW the
  plugin grows to the screen (the host's window is the host's). The drawing scaled to fit, centred. KeyMap saved by
  action name (settings "keys3": new actions never shift the others) and no longer saved over at start-up.
  Next: the pages' own pictures (the kick's waveform, the drums', a finer break), a mixer.
- The look A "ANATOMIE" (25 Nov 2026, FLEXOR, on the mockups https://claude.ai/artifact/PzQ9Aav3nXg8ZX78D3zjUh: "c'est la
  bonne direction, refonte tout le vst avec cet esprit"; before it, "un vrai visuel sur le kick, une vraie waveform ...
  une waveform plus détaillée ... chaque identité de menu du firmware adaptée pour un PC"): under the tabs the sound drawn
  big (Root: SoundHero for SOUNDS › KICK / DRUMS, WavePanel the break elsewhere; none on PATTERN's grid and SONG's
  arranger), the page's parts as cards under it (MenuContent), the pads folded to a strip (Pads compact, PADS ▴ opens
  them, settings padsOpen). The kick: lbcore `lb_pic` (the firmware's own kick_rgb / kick_wave of set.kick, its picture;
  perc_rgb for SN HH CP), on the processor's picture thread (PicThread: it reads the sound's settings only; picLife held
  while it works and by whatever unloads the core), redrawn when `lb_pic_sig` moves; the view zoomed on the tab (ATTACK
  60 ms, BODY / DIRT 400, TAIL 1.5 s with its END, else 700; the chips 60 MS 400 MS 1.5 S AUTO); its card: KICK n and
  its built-in (lb_model kslot, kpre), the 20 memories (PRESETS turned: the kick), ECOUTER (lb_drum_hit 0), COPIER /
  COLLER (SEL + ARP), SAVE, the layers' levels (klev). The break: every pixel its min / max (lb_wave_mm) coloured as the
  FM-1's RGB view (ui::rgb: the lows red, the mids green, the highs blue). The cards (ui::card): a chip in the layer's
  colour (ui::layer: SUB red, PUNCH amber, GRIT green, CLICK blue, TOK violet, everywhere), a few words (ui::subtitle),
  OFF hatched (ui::hatch), values both ways filled from their 0, values with a picture as tiles (iconAt: TAIL's MODE
  and CURVE, D+ TYPE's curves, TOK's TYPE, the layers' effects, a drum's DIRT), a part of one list (PRESET) listed
  whole in a column, MIX / LEVELS / MACRO as faders, MORE's KNOBS as round knobs; an effect's page (a kick's FX1 / FX2,
  EFFECTS' slots) the effect first (lb_fx_list: the effects PRESETS goes through; picked by PRESETS turned); the FM-1's
  spare K3 PRESET hidden on the layers' FX. A firmware fix found on the way (0.9.78 TEST, page_say's 24 bytes).
  Then (FLEXOR: "pourquoi pas encore fait"): an EQ's bands (LOW MID HIGH in dB: the kick's EQ BANDS, an EQ of the
  chain) a curve with its three points dragged (gain up / down, frequency sideways: the nearest values of LOW / MID /
  HIGH and LO FREQ / MID FREQ / HI FREQ, wherever their cards are; MID Q and LEVEL read), its values under it; DIRT's
  picture D+ TYPE's curve big, bent by DRIVE; PATTERN's lanes as tall as the room (SeqPanel rowH scaled), the break's
  steps in the RGB colours; SONG's arranger in cards, each pattern block its group's colour (P1-16 red .. 49-64 blue)
  and its kick, snare and hat drawn small (lb_patterns, fetched while SONG shows).
- Any screen (25 Nov 2026, FLEXOR: "le plein écran n'est pas adapté à un écran 16:9 ... adapté à tous les écrans"): the
  editor no longer keeps 16:10 (no fixed aspect, limits 960 x 600 to 7680 x 4320); LBE::resized scales by the smaller
  ratio and gives Root the window's own shape, 1440 x 900 or more (Root::resized, Header, Tabs, Pads, SoundHero lay out
  from getWidth / getHeight: wider, the pictures and cards; taller, the menus, the sequencer, the arranger); a DAW's
  full screen takes the screen's area. Faders that stuck while dragged (FLEXOR: "des faders restent bloqués après
  avoir un peu bougé"): the cards laid out again under the hand lost it (dragP nulled); MenuContent keeps `dragKey` and
  finds it again after a rebuild. The header's window button (left of MENU; FLEXOR: "un bouton de fenêtre cliquable ...
  plein écran avec bordure"): screenMode 3, the window maximised with its bar (DocumentWindow::setFullScreen; in a DAW,
  the screen's area), again: back; MENU › Affichage › Agrandir too; ESC back.
- The FM-1 as the controller (25 Nov 2026, FLEXOR: "contrôler les touches du clavier et les knobs du VST avec la
  machine ... les touches actionnées visibles sur le daw et sur la machine (rétroéclairage)"): the firmware's
  CONTROLLER (0.9.79, its app.c `ctl_on` has the protocol: channel 16 both ways). MENU › Machine FM-1 › Jouer le VST
  avec le FM-1 (settings fm1ctl, read by the processor at its start). `plugin/Source/Fm1Ctl.*`: the FM-1's own ports
  (each opened when free, looked for each second; closed while Fm1Link's backup runs), two lock-free FIFOs to the
  audio thread. The processor's `ctlServe` (processBlock and idlePump): CC 127 1 each second, the LEDs from lbcore
  `lb_lights` (ABI 13: plat_lights' masks) as notes, changed ones every audio block and all every 5 s (and at once when the FM-1 comes in), Fm1Ctl's thread
  woken by flush() (FLEXOR: "la latence très minimale"; Windows' short waits are ~16 ms); the header's toast and MENU
  say the host's buffer (bufferMs: most of the delay); `ctlApply`: notes to
  lb_button / lb_key, CCs to lb_turn_hw (ABI 14: at once, SELECT the tempo as on the FM-1, FLEXOR: "SELECT change le
  tempo en mode contrôleur"; the VST's own tabs still never) / lb_master. Channel 16 from the DAW is the FM-1's while on (never notes for the
  core), applied only when its own port is not open (no doubles). Its state in the header (FM-1 ... / FM-1 *), its
  held keys lit on the pads (fm1Keys, fm1Buttons); gone 2.5 s: what it held let go. lbtest checks it through the DAW
  (channel 16's first white key heard, channel 1's not); coretest the lights. Its white keys play the slices on SEQ too,
  as on HOME (FLEXOR: "ne pas commander les pas du séquenceur de la VST en mode controleur avec les 16 white keys":
  lbcore lb_ctl_keys (ABI 16), the firmware's LB_BIG lb_ctl_slices, set by ctlServe while the FM-1 answers).
- The keys' own settings (25 Nov 2026, FLEXOR: "gérer les paramètres des touches du clavier en faisant un clic gauche
  dessus, sinon difficile de configurer en mode controleur"): a left click on a pad opens KeyPanel (a white key's
  LENGTH PITCH MODE DECAY, a black key's function's four knobs, LATCH among them: KIL X2 X4 TRI's since the firmware's
  0.9.80 table), < > a step (SHIFT 5), dragged sideways, JOUER held plays it; a right click on a pad plays it; following
  the FM-1 (controller), its key pressed shows its own. lbcore lb_key_knobs / lb_key_knob_turn (ABI 15: keys.c
  key_knob_*, pads.c pad_knob_*, arp_foc for an ARP key), the processor's kkWant / keyKnobsIfNew (30 a second) and
  CmdKeyKnob. KnobBar (controller on): K1-K4 as the FM-1's foot names them (SEL's while held), values, gauges, the one
  turned lit; the card the FM-1's knobs turn now names its settings K1..K4. The kick card says PRESETS goes through
  KICK 1-20 while the PRESET list loads a built-in (FLEXOR saw "3, 5, 4": the memories' built-ins, KMEM_ORD, are not in
  the list's order). The cards follow ALGORITHM (FLEXOR: "il faut que la barre sur le côté s'aligne automatiquement"):
  MenuContent::followLive scrolls the live card into view when it changes (the hand's scrolling kept otherwise).
- Waveforms (25 Nov 2026, FLEXOR: "configurer les types de waveform ... les kicks ... rekordbox serato 3band ... garder
  aussi l'option actuelle"): chips on the break's picture and on the kick's / drums' (settings waveStyleB, waveStyleS):
  ACTUEL (the VST's own), RGB, SERATO, 3 BAND, BLUE (the firmware's common.c wave_col, Ui.cpp ui::waveColumn), FM-1
  (its WAVE TYPE, lb_model.wstyle). The split redraws the break (FLEXOR: "le split ne redessine pas de waveform"):
  lb_wave's serial moves with a checksum of 64 samples and the slices, the split writing where the break was.
- The Master's waveform (25 Nov 2026, FLEXOR: "une waveform intégrée dans la partie supérieure droite de la fenêtre ...
  la waveform du Master ... l'agrandir ou la faire flotter pour la mettre sur n'importe quel écran et la superposer"):
  the processor's `mwFeed` (processBlock's output, and idlePump's when no audio runs) a column every ~2.7 ms (min, max,
  three bands), a ring of MW_N; MasterView (PluginEditor.cpp) in the header where the message box was (the message
  over it; + big over the page, ^ its own window), big (Root masterBig, FLOTTER, X), MasterWindow (always on top of
  every window, its place kept: masterWin, masterFloat reopened at start); its look waveStyleM. The kick's EQ curve
  (FLEXOR: "il ne faut pas que sur le graphique du kick je puisse changer autre chose que le niveau de dB"): a point
  taken by its column, its gain alone; the frequencies their own settings', drawn from the last seen (hzSeen).
  MachineWindow and MasterWindow read their saved place before sizing themselves (`ready`: the window's own sizing
  had been kept as the player's, 240 x 240 each time).
- Windows and full screen (26 Nov 2026, FLEXOR: "quand j'utilise le bouton cliquable pour agrandir la fenêtre elle n'est pas a l'échelle et le bas va un peu plus bas et n'est pas visible"): the header's window button (screenMode 3) no longer uses the OS's maximise (it ran under the taskbar): the window set to the display's userArea, its native frame inside it (peer getFrameSizeIfPresent); back: its place before. MachineWindow and MasterWindow keep their saved place on a screen there is now (`onScreen`: a monitor unplugged, the title bar always reachable, the preview square). importFm1 / takeFm1 hold picLife too (the pictures' thread off while the core is rewritten). "Tout récupérer du FM-1" crashed for FLEXOR: not reproduced here (the core imports real 0.9.81 backups, BEGINNER and EXPERT, all groups, 40 corrupted ones, then every page scanned: no fault).
- The icon (26 Nov 2026, FLEXOR: "le personnage du VST soit l'icone du .exe (le loaf lord)"): plugin/Resources/icon.png (512, the face whole, rounded) and icon_small.png (256, cropped tighter for 16-32 px), made from loaflord_face.png; juce_add_plugin ICON_BIG / ICON_SMALL: the Standalone's .exe and its window.
- The grid's playhead (26 Nov 2026, FLEXOR: "quand elle est blanche et qu'elle va sur une case blanche ... on ne voit pas bien ... une sorte d'ombre ... plus foncé quand il passe sur une step qui est active ... dans les skins où il y a 2 couleurs, gérer ça avec la deuxième couleur"): SeqPanel::drawDrumStep, the step playing a shadow under it, its frame `headOver` (the skin's white, else hot, accent, ink: the first far enough from the step, `colDist` > 0.32; none: the step's own much darker or lighter), an active step's inside darker (0.45).
- PRE EQ and SUB SPLIT (26 Nov 2026, the firmware's 0.9.82, FLEXOR: "l'eq avant la disto ... et le sub séparé"):
  each kick's `kick_px_t` (kx2.px) carried both ways: core/fm1sync.c kx2_fm1_t (px_tag, px[20] appended; FM1_KX2_OLD
  the object before them: an export keeps that length unless some kick has one, so an FM-1 still on 0.9.81 keeps its
  kx2), sy_kobjs' `P` (the VST's kx2.px; an older FM-1 image's made longer only when a kick with them is put), the
  kick blob's `px` last (SY_KOLD: an older .lbkick, read with them off; the plugin pads it, kickPadded). The DIST tab
  (DIRT until 0.9.81) by either name in PluginEditor.cpp. coretest checks both.
- The PRE EQ's curve (26 Nov 2026, FLEXOR: "la section pré-EQ visuelle comme la section EQ des FX ou du kick ... les
  bouger de haut en bas, mais aussi de gauche à droite"): SOUNDS › KICK › DIST's PRE EQ card draws the EQ curve
  (MenuContent eqPreFor / Card.eqPre: its three bells, LOW's and HIGH's Q 0.8 and MID's MID Q, as kick.c; -18 .. +18 dB,
  eqRange), each point the nearest one where clicked, dragged up / down its gain, sideways its frequency (eqDb, eqHz:
  LOW / LO FREQ, MID / MID FREQ on PRE EQ, HIGH / HI FREQ on PRE EQ +), its values beside it while held. The kick's
  EQ and the chain's stay as they were (the gain alone, FLEXOR's).
- Firmware 0.9.87 (27 Nov 2026): KICK › DIST's PRE EQ a part a band, PRE LOW / PRE MID / PRE HIGH (chips PRE L, PRE M,
  PRE H), each LOW DB / LOW FREQ / LOW Q (MID, HIGH alike); the curve on PRE LOW's card (eqPreFor: PRE LOW with LOW DB,
  or the old PRE EQ), its points by the new names, each band's own Q in the drawing (LOW Q, MID Q, HIGH Q); SCREEN FX's
  LOAF LORD rain through lb_scan as any.
- Firmware 0.9.91 (27 Nov 2026): the PRE EQ's FREQ heard again (0.9.87-0.9.90 wrote each band's Q over its frequency in
  the firmware's kick.c: the VST's 0.9.87 had it too); the FM-1's SEQ grid to its foot (the preview's alone).
- Firmware 0.9.92 (27 Nov 2026): smoother for live (the DJ and drum filters ~80 ms, the FX slots' knobs and MIX gliding,
  the SUB SPLIT's fade to OFF, the PRE EQ's bells by band); each PRE band's FREQ 20 Hz .. 12 kHz (the PRE EQ curve's
  points go that far: its option lists are the firmware's) and K4 RESET (five detents right) on PRE L / M / H.
- Firmware 0.9.93 (27 Nov 2026): the black key PEQ (the kick's whole PRE EQ on / off), REC MODE (ARP › SEL BLK K4:
  BLACK KEYS makes REC a second SEL, its tabs REC and REC K through lb_scan as any), REC no longer a black key (the
  pads' twelfth is the REC button: RECORD, or SECOND SEL in that mode, lit while held or locked: lbcore lb_model), the
  bank eight breaks (AMEN10 AMEN20 UPDOWN AMEN19 FOCUZ DETEST AMEN14 SATAN; the VST's bank file has all 98 anyway).
- Firmware 0.9.94 (27 Nov 2026): FLEXOR LAYOUT's three layers (alone, SEL, REC: picking it sets REC MODE BLACK KEYS),
  SEL and REC never crossing (a press of one frees the other), SEL + REC clearing on SEQ only, the PRE EQ's Qs as knob
  functions (PRE LOW / MID / HIGH Q: the cards and ARP › ASSIGN through lb_scan as any).
- Firmware 0.9.95 (27 Nov 2026): RISE's RETURN (its K4, no LATCH), XSUB FREQ's floor at 40 Hz, SATAN 200 out of the
  FM-1's bank, set2 (the settings past settings_t, after the KICK LAB in OBJ_KLAB: fm1sync copies the object whole, so
  it travels; knob codes to 255: the kick blobs (.lbkick) will need set2's skx once a code passes 31), CHAOS's styles,
  MATH SHIFT, big rolls, CHAOS+ (HOME's fifth tab: the cards through lb_scan as any), the CHS key's LATCH and SEED.
- Firmware 0.9.96 (28 Nov 2026): the black keys KDR KSN KHH KCP (the drums, the snare, the hat, the clap off / on; the
  pads name them through lb_model, the KeyPanel shows no knobs for them), BKF_N 34. The first VST with its Mac version.
- Firmware 0.9.97 (28 Nov 2026): MIX › FILTERS (the break and drum filters' kinds, RESO, KICK SWITCH: the cards through
  lb_scan as any), the 909 drums as the base, HH / OH: each hat step closed or open (lbcore lb_seq_t `hopen[32]`, ABI 17;
  SeqPanel draws an open hat step's top hollow with "OH", the step inspector's HH / OH sends lb_step 2 c 0, the
  firmware's K1 of a held hat step; coretest checks it), the hat's SPACE K1 OH DECAY / K2 OH LEVEL, HI-HAT now HAT.
- Firmware 0.9.99 (28 Nov 2026): the Drums Lab's twelve DnB / crossbreed drum presets, the reverb at 11.025 kHz (half its
  RAM and CPU, the same tail), eight motions (M1-M8, chains M5+M6 M7+M8 M5>M8), a changed group parked while playing (no
  SAVE OR STOP), the FM-1's dub line 0.65 s (the VST's own 2 s unchanged), SPEAKER (no speaker here: LB_BIG never cuts).
  The menus through lb_scan as any; nothing in lbcore changed. Numbers on: 0.9.100, 0.9.101 ... (never 0.10).
- Firmware 0.9.101 (29 Nov 2026; there was no 0.9.100): the SNARE LAB (the snare's parts after SPACE: CRACK, BODY,
  NOISE, CLAP, CLAP +, GATE, MAKE: the cards through lb_scan as any; each snare memory's in set2.slab, after the KICK
  LAB in OBJ_KLAB, so it travels with fm1sync's whole objects), XSUB FREQ on a knob the frequency alone, a break picked
  in a drop's build in at the drop. Nothing in lbcore changed.
- Firmware 0.9.102 (29 Nov 2026): the HAT LAB and CLAP LAB (the cards through lb_scan as any), the drums' pages as the
  KICK menu (their tabs their sections P SOUND SHAPE SPACE ..., EDIT the next drum KICK SN HH CP round; SELECT past
  the last tab the next sound), a P tab first (the KICK menu opens on P: coretest turns SELECT once to ATTACK), SEQ's
  BAR and LANE views (the PATTERN tabs P1 BAR LANE FULL DRUMS GROOVE: seqView true on all but GROOVE). lbcore ABI 18:
  lb_model_t `drum` (1..3 SN HH CP on DRUMS), heroKind reads it (tab_on was the drum before); the hero's drum row picks
  one by EDIT presses (LBE::pickDrum, pendingDrum: one every 250 ms, at most 4).
- Firmware 0.9.103 (30 Nov 2026): HOME › SHRED (breakcore schemes and moves, the black keys SHR and SCH: the cards
  and pads through lb_scan / lb_model as any), SEQ › STEP (the PATTERN tab STEP shows its cards, not SeqPanel:
  seqView false there), SONG › DROP rearranged (AFTER DROP KICK), the drop at the loop's end. The firmware's
  rec_key_on is gone (REC was never a black key since 0.9.93): lbcore's key 11 is always REC.
- Firmware 0.9.104 (1 Dec 2026): HOME › POLY (a sequencer of the break's kick, snare and hat slices with its own 16
  patterns and 12 built-in presets, ALGORITHM the row, the white keys its steps: the cards through lb_scan as any), the
  black key PLY, SHRED's fourteen schemes, RISE's RETURN 1/16 and 1/8, HOME's tabs without LIVE, the drums and the
  kick's voice from fast RAM (the FM-1's second core: none in the VST's core, CPU2_ON off), AMEN20 164 out of the FM-1's
  bank (the VST's bank file has all the breaks anyway). Nothing in lbcore changed.
- Firmware 0.9.105 (1 Dec 2026): POLY renamed BRK SEQ, right after SPLIT on HOME; its LOOP and FX rows, lanes 1-15 steps
  too, SHRED's fourteen schemes as its presets (SHRED: MOVE and EVERY alone; the SCH key BRK SEQ off / on as BSQ), the
  FM-1's page laid out to show everything, SEL + ALGORITHM the break there. The cards through lb_scan as any; nothing
  in lbcore changed.
- Firmware 0.9.106 (1 Dec 2026): KDR KSN KHH KCP's K1 LATCH (the KeyPanel shows it through lb_key_knobs as any key's
  knob), a held key's empty knobs the page's, the FM-1's context cards framed (its own screen). Nothing in lbcore
  changed.
- Firmware 0.9.107 (1 Dec 2026): REC + ALGORITHM the BRK SEQ pattern (REC MODE BLACK KEYS), its patterns named BP1-BP16,
  one turned in a build waits for the drop as the kick and the break; the breaks' order (set2.bord, the site's Breaks
  page: none in LB_BIG past 24 breaks, the VST's own order kept). Nothing in lbcore changed.
- Firmware 0.9.108 (2 Dec 2026): BRK SEQ's PICK (MIX K3; CLEAR on K4 left), LOAD (the FX row's K4), RESET › BREAK
  PATTERNS, seven new D+ TYPEs (FILTER MORPH PUNCH FEEDBACK GRIT SLEW STARVE: kick.c's TERROR block, kv_t a little
  larger), ROLL VIEW, HOME's K2 named BRK FLT, the drop's kick on the build's last beat. The cards through lb_scan as any;
  nothing in lbcore changed.
- Firmware 0.9.109 (2 Dec 2026): the knob cards' new look (outlined, the name in a band on top, a context's in its
  colour; the FM-1's own screen, so the preview's alone), BRK SEQ's MIX after each bar's rows on ALGORITHM and drawn as a
  stage of its own, PICK FOLLOW to start, the seven D+ TYPEs of 0.9.108 removed (KICK_T_TYPES 9 again: a kick saved on
  one plays FOLD; the D+ TYPE card's list through lb_scan as any). Nothing in lbcore changed.
- Firmware 0.9.110 (2 Dec 2026): BRK SEQ at BREAK TIME HALF: its steps the break's own 16ths (on_step every other
  16th), every step heard, the pattern as long as the break; its rolls, STOP and a SEQ step's ROLL in the break's 16ths.
  Nothing in lbcore changed.
- Firmware 0.9.111 (2 Dec 2026): BREAK TIME's third value HALF FAST (BRK SEQ in the tempo's 16ths as before 0.9.110:
  the cards through lb_scan as any), the black keys' latched switches (KIL KBR X2 X4 TRI, KDR KSN KHH KCP) kept with SAVE
  in set2.sw (OBJ_KLAB: fm1sync copies it whole). Nothing in lbcore changed.
- Firmware 0.9.112 (2 Dec 2026): the KICK menu's tabs P ATTACK BODY TAIL DIST EQ FX1 FX2 MORE: DIST's new HARMONICS, DRIVE
  ENV, WRECK, MB DRIVE; the EQ tab PRE L M H then the KICK EQ as LOW / MID / HIGH (cards named so, each DB FREQ Q LEVEL;
  EQ B / EQ S gone from MORE). The PRE EQ's curve still found by its card's title PRE LOW (eqPreFor): it shows on the EQ
  tab; the KICK EQ's curve on its LOW card (2 Dec 2026, FLEXOR: "ajoute la courbe sur l'eq du kick"): `eqKickFor`,
  Card.eqKick; the two EQs' settings share their names (LOW DB ..), so every EQ read and write is scoped to its own
  cards (`eqScope` 1 PRE, 2 the KICK EQ, 0 any: findP / findPm through `inScope`, set by drawEq and the mouse from
  `scopeOf(card)`); its curve the firmware's own sums (eqGain: the shelves' and the bell's |H|^2 with their Q, then
  LEVEL); a point dragged its gain alone, as the EQ BANDS card's was. Their subtitles in Ui.cpp. MIDI clock in without a
  Start (the firmware's issue #6) the FM-1's alone. Nothing in lbcore.
- Firmware 0.9.113 (3 Dec 2026): the MIDI clock in set on every 8th (the host's transport is the core's clock in: the
  loop held to the DAW's beats tighter, measured at real time with the processor's own blocks of 512, +0.027 of a 16th
  on 0.9.112, +0.008 now, no drift), and another firmware's saves no longer read (a mark in the settings and set2:
  fm1sync copies both objects whole, so the mark travels). Nothing in lbcore changed.
- The host's tempo (3 Dec 2026, FLEXOR: "sur ableton mac le bpm ne se synchronise pas et ne s'actualise pas correctement
  avec la vst ... pour tous les supports imaginables"): the core fitted the tempo from the clock's ticks stamped by the
  PC's wall clock: stopped, it kept its own; at a start it played two beats at its old tempo (measured: nearly a 16th
  ahead, back in 1.5 s); uneven callbacks moved it; a bounce could not be fitted. lbcore ABI 19 `lb_host_tempo` (the
  processor's hostClock every block, playing or stopped, 0 with SYNC off), lb_audio's `lb_frames`, lb_midi_in pushing
  each tick's frame (`lb_tk_ring`): the firmware's LB_BIG (dev dabe522) sets the host's tempo as it is and times the
  loop's sync in the core's samples. Measured (a stand-in for the processor, 512 / 1024 blocks, callbacks 12 ms uneven, a
  bounce): the tempo exact from the start and at once on a change, the loop within the measure's own 256-frame
  granularity. coretest: the host's tempo followed stopped. Not in a real DAW by Claude.
- DAW mode (3 Dec 2026, FLEXOR: "un mode mute dans la VST pour que lorsque je joue un pattern midi dans ableton la vst
  démarre et s'additionne ... déclenché par le clip, un mode DAW"): the parameter "daw" (DAW mode, automatable, saved
  with the project), the header's DAW button left of SYNC's place above it (lit on; "DAW >" while heard). While the host
  plays, the output gated (PluginProcessor.cpp processBlock: `dawGate`, `dawGain` 5 ms ramps): opened by any note-on
  from the host (not channel 16 while the FM-1 is the controller), shut at the bar line once a whole bar has passed
  without one (`dawLastPpq`; no position: two seconds); the core runs on meanwhile, so it comes back in time. Host stopped:
  heard, to edit. lbtest checks it (no note silent, a note heard, five seconds without silent).
- MIDI out (9 Dec 2026, FLEXOR: "quand je lance un rec dans Ableton, le pattern MIDI s'ajoute, mais rien n'est dessiné
  dedans et rien n'est enregistré ... il me faut un fix absolument"): the plugin gave no MIDI (producesMidi false), so
  nothing played on it reached a DAW's recording. Now NEEDS_MIDI_OUTPUT / producesMidi: lbcore taps the firmware's own
  calls that sound a slice or a drum by hand (lbcore.c `#define brk_key lb_tap_brk_key`, kick_hit, perc_hit around the
  rfm1.c include: a white key, MIDI in, KCK SNR HAT CLP, REC's drum lane, a drum heard on its page, the Studio's ED_ACT;
  not the sequencer's hits, the render's own; not lb_drum_hit, the window's audition), ABI 29 `lb_perf_out` (slices
  48..63 channel 1 held as the keys, `lb_sl_on` so a let-go of every key sends only those on; drums 36 38 42 46 39
  channel 10, on and off at once; each with the core frames since). The processor's `perfDrain` after each produceCore
  places them in the block (the frames back from the last made, at the host's rate) and hands them out after the audio;
  the host's own slice / drum notes fed to the core are marked (`echoNote`, 44 as 42) and their report dropped within a
  quarter second (`echoN` / `echoT` / `echoDrop`), so a clip recorded from the output and played back in is not doubled;
  not ready: the host's MIDI cleared, never handed back. The black keys (same day, FLEXOR: "rajoute aussi les touches
  noires dans le MIDI"): lb_key reports a black key pressed by the player (window, computer keys, the FM-1) as notes
  64..74 channel 1, on once and off once (`lb_bk_on`), then `lb_key_raw` (the old lb_key); lb_midi_in takes notes 64..74
  (any channel but 16) and presses that key through lb_key_raw (not reported, so no echo), whatever the key does
  (a roll, ARP, KIL, NTE ...). Coretest: black key 5 out as 68, 66 in taken and not reported.
  Ableton: a MIDI track, MIDI From the LOAF BREAKER track's "LOAF BREAKER", Monitor Off, armed; MIDI To that track to
  play it back (README). coretest (a white key 50 on / off with its velocity, a snare 38 channel 10), lbtest (the FM-1's
  key through the DAW out as 48 on and off, nothing else; the DAW's notes never sent back).
- Outside the engine's sound (3 Dec 2026, FLEXOR: "met tout", within his rule above): plugin/Source/Dsp.h
  `SincResampler` (48 taps Kaiser beta 8.6, 512 phases linearly mixed, cutoff 0.95 of the lower Nyquist; the core's
  44.1 kHz to the host's rate in processBlock: rs.needed / push / process; measured against JUCE's Lagrange 4 points at
  48 kHz: flat to 18 kHz (-0.36 dB at 19.5 k) and > 90 dB clean, where Lagrange lost 2.5 dB at 16 k with its images 13 dB
  under), its 24 input samples' latency told the host (setLatencySamples); `Loudness` (BS.1770 K-weighting, momentary,
  short-term, integrated gated, true peak 4 x 12 taps) on the output, shown only (the header's Master view: LUFS S and
  TP; big / its window: M S I and TRUE PEAK), the integrated reset at each host start. Macros: parameters MACRO 1-8
  (automatable), MENU › Macros a firmware knob function each (lbcore ABI 20 lb_sk_n / lb_sk_name / lb_sk_get / lb_sk_set:
  track.c's SK_NAME, sk_norm, mo_put), params.state "macros"; processBlock moves a function when its macro moved,
  a function just given takes the macro to its value (macroSt 1 read on the audio thread, 2 handed to the host by the
  editor's timer, macroPoll). The pattern as a MIDI clip: the sequencer's chip MIDI > GLISSER DANS LE DAW
  (patternMidi: drums channel 10 36 38 42/46 39 with HITS as ratchets, the break's steps as notes 48.., 2 or 4 bars, the
  tempo) dragged out (performExternalDragDropOfFiles, a .mid in the temp folder). Presets: MENU › Presets, the whole VST
  (getStateInformation) as .lbpreset in Documents/LOAF BREAKER/Presets and its folders; loaded by setStateInformation.
- KICK, DRUMS, BREAK outputs (3 Dec 2026, FLEXOR: "met tout"): three optional stereo buses after the main one (the
  DAW turns them on: Ableton's "LOAF BREAKER" outputs on an audio track's input, FL Studio's wrapper's outputs). The
  firmware's LB_BIG `lb_stem` (dev 5692adb: each as it goes into the chain, the kick after its KICK EQ / FX, the drums
  after their filter, the break after HOME's DJ filter; the GAP on them; mono, the right side a copy), lbcore ABI 21
  `lb_audio_ex` (3 floats a frame), the processor's `sfifo` beside `fifo`, two more SincResamplers (`rsS`: KICK + DRUMS,
  BREAK), the volume and the DAW gate on them. The chain's FX, the limiter and the send effects are the main output's
  alone: the three outputs are not its parts summed. Stems are recorded by the DAW (no export of the VST's own).
  coretest: each heard; lbtest: the four buses on, the break heard on its own (its buffers as wide as the buses).
- Firmware 0.9.117-0.9.119 (3-4 Dec 2026): CLOCK IN X2 and /2, KIL's LINK TO, the black keys' settings leaving K3 to
  the page; PATTERN's tabs P1+BP1 BAR LANE FULL STEP GROOVE (seqView: the grid but on STEP and GROOVE / GRV; KICK+BRK
  in 0.9.117-0.9.118 only), BRK SEQ HOME's last tab again (its cards through lb_scan as any), each pattern its own BRK
  SEQ pattern (set2.pbp: fm1sync copies OBJ_KLAB whole); the shortcuts: SEL + SELECT the tempo on every page (the VST's
  own SELECT still never: its tabs), HOME held + SELECT HOME's tabs, SEL + ALGORITHM the break, SEL + PRESETS the kick
  (the KICK menu: the pattern), REC + ALGORITHM BREAK TIME, the black key BTM (BKF_N 38: the pads name it through
  lb_model), SYSTEM's ALGORITHM the part's element, SHRED's PRESETS the MOVE; RESET ALL's screen plain text. Nothing in
  lbcore changed.
- Firmware 0.9.122 (4 Dec 2026): BRK SEQ's row framed and SELECT the bar (the FM-1's own SELECT in controller mode),
  the black keys HRM SCR SCK D+ WRK MBD DEN PNC GRT CLK and their pages as a grid (0.9.121), a safety detent at OFF on
  every setting with one (common.c off_turn: held OFF_GUARD_MS, the back-from-OFF recall gone; off_hold keeps lb_scan /
  lb_options / lb_set exact), the Studio's MODEL / VIEW / INPUT (main.c edx_*: the device's; cap_tab / cap_part /
  cap_card call lb_cap_* in LB_BIG as before). The VST 0.9.122 carries the import crash's fix (lb_patterns' own buffer)
  and the FM-1's place framed in controller mode.
- Firmware 0.9.123 (5 Dec 2026): EFFECTS' BREAK MIX (the break's kick, snare and hat slices by the Slice Map's roles,
  K4 ACTIVE WITH KICK / NO KICK / ALWAYS; FXT_BMIX 16 past BRK_NFXT: never a kick slot, so fm1sync's kfx clamp stays),
  BREAK TIME's guard (HALF holds coming down from HALF FAST; off_hold skips it), SHRED's EVERY OFF; the cards through
  lb_scan / lb_fx_list as any. core/optdump.c dumps every setting's values for the firmware's Studio
  (tools/studio_opts.py). Nothing in lbcore changed.
- Firmware 0.9.124 (5 Dec 2026): BREAK MIX out of the FX chain into MIX › BRK MIX (its cards through lb_scan as any;
  K4 ACTIVE OFF / WITH KICK / NO KICK / ALWAYS) and the black key BMX (BKF_N 49: the pads name it through lb_model);
  SHRED's K3 LENGTH and K4 WHERE. Nothing in lbcore changed.
- Firmware 0.9.125 (5 Dec 2026): BRK MIX's ACTIVE ON KICK, KIL's K3 LINK FX, OCT- / OCT+ picking themselves on SEL BLK /
  REC BLK (the cards through lb_scan as any); the FM-1's own flash packed tighter (its splash, the vinyl's face, an IR
  pass: none of it in the core). The kicks' blobs and picks (5 Dec 2026, a gap since 0.9.112): sy_kick_t carries set2's
  per kick too, after px: `wr` (WRECK), `ps` (HARMONICS, MB DRIVE, DRIVE ENV, the KICK EQ's shelves' Q), `skx` (the
  knob codes' bits 5-7: set2.skx for the kick playing, skxm for the others); sy_kobjs' `S2` (OBJ_KLAB past the KICK LAB,
  S2_MAGIC; 0: left as it is), lb_kick_render's too; SY_KOLD2 an older blob (them off). coretest: into an FM-1 image and
  back, an older blob.
- Firmware 0.9.127 (6 Dec 2026): MIX › DYNAMICS K4 D SPARE (what the DUCK spares), BRK MIX's ACTIVE ON 5+13, CROSS
  leaving the first kick after KIL alone, the rolls' K2 START (NOW / NEXT GRID / NEXT 1/8 / NEXT BEAT: the KeyPanel
  through lb_key_knobs as any), BEGINNER's KICK DIST and TONE (unseen here), no micro-cuts after VARY's ghosts nor a
  reversed hit (the engine: heard here too). The cards through lb_scan as any; nothing in lbcore changed.
- Mode X (8 Dec 2026, FLEXOR: "dans la VST de base ... un mode où je peux cliquer et avoir le design de la VSTX, mais
  toujours avec toutes les fonctions de la machine ... éditer mes kicks comme sur la VSTX, mais sans avoir les menus de la
  FM1"): plugin/Source/XMode.cpp, VST-X's one page over the firmware's core (the header's X button, MENU › MODE X, settings
  xMode; its MODE FM-1 button back; LOAF_TEST_OPEN=x opens it, LOAF_TEST_XPANEL=KICK,DISTO its windows). Drawn at 1280 x 830
  (XMode.h XW / XH), scaled. Every knob is a firmware setting reached by its address without moving the page the FM-1 shows:
  lbcore ABI 26 `lb_x_read` / `lb_x_turn` / `lb_x_step` / `lb_x_options` / `lb_x_parts` (lb_xaddr_t: kind 1 a kick part, 2 a
  drum's page, 3 a page and its tab; kind | 0x80 an effect slot's EFFECT and ON), the whole `ui` saved and put back around
  each visit, off_hold set; the processor's xWant / xIfNew / xStep / xTurn / xAskOptions (serveX on the audio thread). The
  page: the break and its slices' roles (lb_wave, lb_view 4), the pattern with the break's lane, BRK SEQ's five and the
  four drums (lb_seq / lb_step, lb_bseq / lb_bseq_edit), the step's settings, the black keys, KICK (the firmware's picture,
  LAYERS, DISTO), DRUMS, MIX, and VST-X's floating windows (PRE EQ, KICK EQ, DISTO, SUB, SCULPT, BRK MIX, CHAOS, SPLIT,
  BUILD, ARP, DUCK, CROSS, FILTER, MASTER, FX, the KICK / SNARE / HAT / CLAP editors: every section and part of the
  firmware's KICK menu and drum pages). The FM-1's menus never shown there.
- COPY and PASTE (8 Dec 2026, FLEXOR: "quand il y a un bouton copier coller il faut un bouton copier et un bouton
  coller"): never one button doing both. The firmware's SEL + ARP (main.c kick_clip, perc_clip, drop_clip) as lbcore
  lb_view_edit(8, op 1 copy / 2 paste, what 0 the kick, 1..3 SN HH CP, 4 the drop): the kick card, the drum rows, mode X's
  KICK, DRUMS and BUILD. Paste only onto another place (the firmware says why not).
- English (8 Dec 2026, FLEXOR: "il faut que les VST soient en anglais"): every word a player sees in English (menus,
  toasts, dialogs, the manager, the keys' editor, the zip's README.txt); the notes stay as they are.
- The firmware on dev (8 Dec 2026, FLEXOR: "vérifie que toutes les commandes qui ont été mises à jour sur le firmware
  soient aussi mises à jour sur la VST"): the submodule at dev (bdcbc7a, after 0.9.127: NTE, the steps' settings) for a
  TEST; a VST release follows the firmware's released commit as ever. NTE's knobs follow the key looked at (lbcore sets
  the firmware's nte_foc as arp_foc); lb_model ABI 27 `bp` / `bp_state` the header's BRK SEQ pattern; a step off with
  settings drawn dimmed (SeqPanel, mode X's grid). coretest: NTE two keys, the clips, an FX slot's effect.
- Firmware 0.9.126 (5 Dec 2026): MIX › CROSS (the kick's attack under a break snare: its cards through lb_scan as
  any; set2.ptest's bytes, so fm1sync's whole OBJ_KLAB carries it), the DUCK sparing a role BRK MIX raises, BEGINNER
  reworked and the TUTORIAL in 18 steps (the core answers EXPERT: unseen here), BRK SEQ's FM-1 grid in two bars of 16
  (the VST's BseqPanel shows every step already), SEL / REC + OCT kept at power-on. Nothing in lbcore changed.
- Firmware 0.9.116 (3 Dec 2026): the rolls on the next step every time (a step with no hit of its own no longer delays
  them; quantised again, 0.9.114's start at once gone), BRK SEQ's 14 new presets, REC + PRESETS on BRK SEQ (LOAD into
  the BP playing). The cards through lb_scan as any; nothing in lbcore changed.
- Firmware 0.9.115 (3 Dec 2026): the KICK, DRUMS, BREAK outputs (above); the FM-1 the same as 0.9.114.
- Firmware 0.9.114 (3 Dec 2026): the rolls' presses (early in a step at once, a tap heard), the core's host tempo
  (LB_BIG, above). The VST 0.9.114: the host's tempo, DAW mode, the KICK EQ's curve already in 0.9.113.
- The overhaul, first version (4 Dec 2026, FLEXOR: "revois complètement la VST ... la VST se comporte sur le firmware
  même si elle garde sa souveraineté ... souvent, je joue sans l'aperçu de la FM1"; his choices on
  https://claude.ai/artifact/QqsnQVPqKBTPwEUtjMnJeG, store `choix/vst`: every view, every extra; the waveform "assez
  visible ... longue" off LIVE): the K1-K4 bar (KnobBar) always, the FM-1's foot as it draws it (the firmware's LB_BIG
  `lb_cap_card` in main.c foot_card, lbcore lb_model's draw_foot capture: lb_model_t kctx 0 page / 1 a key held / 2 SEL
  / 3 REC, kbip, locks; ABI 22), framed as the FM-1's cards (SEL amber, REC red, a key white), the screen's message
  (say) and SEL / REC locked on its left, a card dragged or wheeled turns its knob; the break's waveform 260 high on
  LIVE, a 132 strip elsewhere; a page with no view of its own (Root::screenShown: not LIVE PERFORM, not BRK SEQ, not
  EFFECTS, not the KICK / drums / SEQ / TRACKS views) the FM-1's screen of it, big (FirmScreen), its cards beside;
  HOME › BRK SEQ a grid (BseqPanel: every step of the five lanes, a click a step, the wheel on a lane's name its LENGTH,
  < > the pattern, ON / OFF, the FX row's effects; lbcore lb_bseq / lb_bseq_edit through global.c's pl_* / poly_*);
  IMPORTER MA FM-1 (MENU, and once at the first opening: importWizard, settings importAsked; USB or a .bak, fm1Action
  201-204). The firmware's back-from-OFF (common.c off_turn) left out while lb_scan / lb_options / lb_set turn knobs
  (off_hold). fm1sync: the FM-1's own breaks found by name (set2.un_*, the firmware's 0.9.121) for set.brk, the drops,
  the per-break keys and splits (sy_vf); the import's report names those the VST lacks. coretest: SEL's context, BRK SEQ.
  Next (FLEXOR's list): CHAOS / SHRED, SPLIT, the black keys' three layers, ARP, MOTION, DROP / BUILD, SEQ › STEP views;
  a mixer, help on hover, search, a LIVE layout, WAV breaks dropped in; the drum samples from the FM-1.
- Where the FM-1 is, always seen (4 Dec 2026, FLEXOR: "le mode contrôleur ... visuellement dénoté"; then "j'aime pas
  trop ... les petites fenêtres qui survolent ... plutôt ... la ligne en surbrillance ... soit un curseur, soit le même
  principe de choses surlignées": the banner of the first try taken out): a frame always on what ALGORITHM / K3 is on:
  BRK SEQ's lane (lb_bseq_t row), SEQ's lane and bar (lb_seq_t lane, ABI 25: the break's two bars or a drum's bar of
  16, its head too), the menus' live card (several cards: framed hot), MOTION's K3 LANE (lb_view_t mo_lane), BUILD &
  DROP's column of the tab on, ARP's effect touched last (white, thicker), the black keys' key, STEP's step; and where a
  move lands glows a moment (LBE::navAt: the domain's button, the tab, the live card; navFrame). The processor's
  fm1Ev* (the FM-1's last gesture) are kept, unread.
- The import crash (4 Dec 2026, FLEXOR: "importer depuis la FM1 par USB ... ça a crash directement", "aussi avec un
  .bak"): lb_patterns read another group's patterns through the firmware's edx_bank into ed_ps, the Studio's SysEx buffer,
  never set in the VST: NULL, so a crash at once after importing an FM-1 with patterns past P16 (a VST alone never had
  another group). lbcore's lb_patterns gives it a buffer of its own. Reproduced and checked with LOAF_TEST_IMPORT=FILE.bak
  (the editor imports it 2.5 s after opening, as fm1Action 204). With it, Fm1Link opens and closes the FM-1's ports on
  the message thread only, the controller's thread stopped first (beforeOpen / afterClose): never both threads on the
  same MIDI device.
- The pages' own views (4 Dec 2026, FLEXOR: "les vues de chaos, shred, etc."): lbcore ABI 23 `lb_view(kind)` /
  `lb_view_edit` (1 the black keys: the three layers' keys, the firmware's BK_GRID by family, a function clicked set on
  the key and layer picked; 2 ARP's sixteen effects as pads, held while pressed (lb_key on its white key); 3 MOTION: the
  motion playing's four lanes, < > its kind, REC; 4 CHAOS / CHAOS+ / SHRED: the slices' roles, the loop's 32 steps as
  written and as brk_chaos_peek plays them). PluginEditor.cpp `ViewPanel`, Root's `viewKind` (ARP's ARP / BLACK / SEL
  BLACK / REC / MOTION tabs, LIVE's CHAOS / CHAOS+ / SHRED), the processor's viewWanted / viewIfNew (30 a second) and
  CmdView. Then (FLEXOR: "fais aussi les vues split, drop/build et step"): 5 SPLIT (A and B, each its bar, B < >, ON /
  OFF, the loop as it plays: split_turn), 6 SONG's DROP / BUILD / BUILD BRK (their knobs side by side through
  knob_name / knob_value / knob_turn with ui.tpage 2, 4, 6; the build's progress, DROP: build_click), 7 PATTERN › STEP
  (the steps, the one written next framed, a slice / REST / LOOP clicked written there as the FM-1's step_write,
  stopped only; the step's ROLL < >; FLEXOR: "les glisser directement pour faire ma mesure": a square, REST or LOOP
  dragged onto a step writes it there, a step dragged onto another copies it, ViewPanel dragCode / dragFrom). coretest
  checks each.
- GESTION redone (28 Nov 2026, FLEXOR: "cette page est horrible a utiliser, je veux une refonte plus facile"; his pick B
  of two mock-ups, https://claude.ai/artifact/Bu8yTj3qVDZzkBb9ot8o8Q, store refonte/choix): plugin/Source/Exchange.*
  two decks as a file manager, SOURCE left and DESTINATION right, each LA VST / LE FM-1 / MA BIBLIOTHEQUE (picking the
  other side's swaps them; INVERSER), KICKS / PATTERNS / TRACKS on top (the library: kicks only). A click selects on the
  left (> hears); dragged onto a place on the right, or the selection then a click there, or COPIER (each at its own
  number; the library's at the first places free) is a change (`cart`): the place red, its new name, "remplace" the old
  one; a right click undoes it. Nothing written until APPLIQUER: the library's files, then the FM-1's backup (putFm1,
  putKicksFm1) written at once (USB, or the .bak saved), then the VST (takeFm1, putKicksVst). An unread FM-1 deck offers
  LIRE / .BAK in place; the library deck NOUVEAU DOSSIER, OUVRIR LE DOSSIER, a folder clicked the new kicks' folder, right
  click rename / move / delete, double click rename. LOAF_TEST_OPEN=gestion opens it at once (Xvfb + xdotool checks).
- Firmware 0.9.85 (26 Nov 2026): KIL MUTES, the PRE EQ's gains / frequencies and BRK FLT as knob functions, ARP's
  ASSIGN and MOTION tabs (the cards show them through lb_scan as any tab). The motions are saved after km2 in
  OBJ_KMEM2 (the object longer): fm1sync copies objects whole by their stored length, so they travel both ways.
- Firmware 0.9.86 (26 Nov 2026): ARP's tabs ARP BLK SEL BLK ASSIGN K4 MOTION M SET (ASSIGN a list by family, HOME K4,
  MOTION chains M1+M2 / M3+M4 / M1>M4, M SET), knob functions XSUB FREQ and GATE, black keys XSB and MOT, the sequencer
  without the black keys' row; the cards show the new tabs through lb_scan as any.
- Hosts (26 Nov 2026, FLEXOR: "compatible avec Ableton et FL Studio"): VST3 instrument (Ableton Live 10.1+, FL Studio
  20+ on Windows; on a Mac VST3 and AU: Ableton, Logic, Bitwig ...), stereo out, MIDI in. processBlock works out at most
  prepareToPlay's block at a time (its buffers sized for it; FL Studio's blocks vary); lbtest prepares again with a
  longer maximum and hands blocks of 1 .. 4133 samples.
- Tests: `plugin/Test/HostTest.cpp` (lbtest PATH.vst3 OUT.wav: loads it as a DAW, 48 kHz, host playing 170 BPM: sound,
  state reload, silence after stop) and pluginval, on Linux, Windows and Mac in CI (the whole net: the lot A at the top).
- Download links (26 Nov 2026, FLEXOR: "j'apprécie quand tu me mets un lien de téléchargement directement ici"): each
  reply that brings a TEST or a release gives the zip's direct link (the `vst-test` / `vst-vA.B.C` release's asset)
  once its run has finished.
- **The VST and the FM-1 sound the same** (3 Dec 2026, FLEXOR: "tout ce qui modifierait le résultat de la FM1 ou d'un
  transfert, tout ce qui dénaturerait la nature de cohésion du vst et du firmware c'est pas la peine, pour le reste on
  peut discuter"): nothing in the VST that makes its sound differ from the FM-1's (no oversampling of the engine, no
  other filters, reverb, stretch or rate inside the core, no HQ mode, not even at export) or changes what a transfer
  carries. Welcome: what stays outside the engine's sound (a cleaner conversion of its 44.1 kHz output to the host's
  rate, host automation, multiple outputs, meters, latency reporting, the DAW's workflow).
- Firmware 0.9.128 (9 Dec 2026, FLEXOR: "publie tout"): gapless break changes (the loop's end, split ones too, spread
  over frames), SONG › CHAIN and BRK CHAIN (their tabs from the firmware's own: lb_x PG_TRACK `% NTPART`), HOME's SPLIT
  and SPLIT+ (lb_x PG_SPLIT `ui.sppg`), the breaks browsed while playing, DETEST out of the bank, the MB COMP's simpler
  page. ABI 28: lb_view 5 SPLIT's `sp_disp` / `sp_dname`, `sp_own`, `sp_lvl`, `sp_chg`, `sp_mask`; lb_view_edit(5, 1, a,
  d) any of the firmware's split_turn numbers 0-7 (4 DISPO, 5 B PITCH, 6 B LEVEL, 7 CHANGE; the grid mode left out),
  (5, 2, k) a 16th of the loop A / B (the GRID, from the DISPO shown). PluginEditor's SPLIT view: the four in a row
  (spCtl: DISPO < >, B PITCH, B LEVEL < > 10 % a click, CHANGE), the loop's 32 16ths clicked (spCell). coretest: DISPO
  turned, a 16th of the grid, B LEVEL.
- Firmware 0.9.129 (9 Dec 2026, FLEXOR: "si la wavetable remplace les types de disto ... et que je peux toujours avoir
  les exacts mêmes résultats publie tout"): DISTO's wavetable (KICK › DIST's WT, part 46: POSITION DRIVE SCAN TABLE; D+
  TYPE a place in it, CLASSIC bit for bit as the old types), MB DRIVE out, XSB held K1 down to OFF. The firmware's LB_BIG
  kfxm (128 breaks' splits, kwv) over OBJ_KFXM + OBJ_KFXMB; fm1sync translates kfxm to the FM-1's 24 breaks and back by
  name (FM1_KFXM_*: an image without a wavetable keeps 0.9.128's length), the kick blobs carry `wv` (SY_KOLD3 an older
  one, untagged). lbcore ABI 30 `lb_wt` (the kick playing's curve at DISTO's drive, the curve at the hit with SCAN, the
  table and place, as the FM-1's WT page): PicThread reads it each pass into PicView wy / wya / wtable / wplace / won;
  the DIST tab's picture and mode X's DISTO window (ShaperCurve, its WAVETABLE section in MB DRIVE's place) draw it.
  coretest: the wavetable through an FM-1 image, an older blob, into the VST, the backup, the WT part, lb_wt. The
  submodule on dev's 36af4d1 (0.9.129 + the LB_BIG kfxm split, the FM-1 image the same): `FW_VERSIONS` (FULL_SHA
  VERSION a line) gives build.yml the version of a firmware commit past its loaf-v tag in VST-only code alone.
- Firmware 0.9.130 (10 Dec 2026, issue #9 of the firmware, FLEXOR: "si je lance un play en MIDI alors que je suis sur le
  menu Home, ça ne déclenche pas la track. Mais si je suis sur le menu track et sur le menu play, oui"): a MIDI Start
  (the host's transport here, SYNC on) on SONG › TRACKS or PLAY plays the track picked there from its first item
  (track.c track_ext_start); elsewhere the pattern as before. The notes' MIDI channel (SYSTEM › MIDI's ALGORITHM) is the
  FM-1's alone (!LB_BIG: the core never filters a channel). Nothing in lbcore changed.
- Firmware 0.9.131 (14 Dec 2026, FLEXOR: "rajoute une 4eme option pour le break time : DOUBLE"; "publie tout"): BREAK
  TIME's fourth, DOUBLE (bk[BK_BHALF] 2: the break at twice the tempo, the drums at it), its values through lb_options /
  lb_scan as ever (X mode's TIME selector bound to PG_HSET K4 the same way); the big text read from the packed fonts
  (common.c cv_textn), the kick's voice from hit to hit (bit for bit), KICK › MORE › CPU, the split's decode halved.
  Nothing in lbcore changed.
- Firmware 0.9.135 (15 Dec 2026, FLEXOR: "oui" to the VST at it): the FM-1's HOME slice boxes in the strip's colours
  (its screen only); nothing else of the VST's changes.
- Firmware dev 3152b64 (16 Dec 2026, a parity sweep, local, not pushed): the rolls without micro cuts (the engine, by
  the bump). HOME's short tabs read too (the firmware draws SPL+ and CHS+ since SPLIT+: the split and chaos views were
  lost there). GESTION's pattern pick carries the pattern's BRK SEQ pattern (set2.pbp, as SEL + SEQ copies it). lb_model
  bp names a BRK CHAIN ("B1 BP3"); lbcore ABI 31 `pat` / `pat_state`: the pattern as the FM-1's header names it ("P3>",
  "C1 P3", "C2>"), the header's label CHAIN C1 and its P amber while one is asked; `ch_n` / `ch_at` / `ch_drop` /
  `ch_land` HOME's chain bands (track.c chain_rows / chain_landing, ch_drow), drawn over the break's wave on LIVE. Mode
  X's SPLIT window SPLIT + too; KICK › MORE › CPU the FM-1's screen of it (its stage table). coretest: each.
- Firmware 0.9.134 (15 Dec 2026, FLEXOR: "publie tout"): the pattern chains of 4 or 8, a drop in a chain landing every
  four places, BRK CHAIN free, HOME's chain bands, BRK MIX's ACTIVE KICK PLAYS / KICK KILLED, every text framed. The
  library 134 breaks (FLEXOR's 29 more): the bank 192 (core/build_bank.sh --slots 192; the firmware's LB_BIG WK_NB and
  BANK_NSLOTS 192), a VST save of 128 breaks read through the old layout (app.c kx2_load / kfxm_load, lb_old: splits,
  white keys, PRE EQ, wavetable kept; checked against a save of 0.9.131's core). The submodule on dev's 3a8f372
  (FW_VERSIONS 0.9.134). Nothing in lbcore changed.
- **The new LOAF BREAKER in the VST** (25 Dec 2026, FLEXOR, of the firmware's release: "Prépare tout, y'aura des petites modifs quand j'aurais testé"): built on the branch `next`, **released 26 Dec 2026 as 0.9.138** with the
  firmware 1.0.0 in it (the entry on 0.9.138, below); `next`, main and release are the same commit since. LB_ABI 32. The firmware's notes on each function: its docs/notes/*.md.
  - *Mode X's addresses* (lbcore.h `lb_xaddr_t`): the firmware's own numbers of today (its ui/studio.c, `EDX_DOOR[]`): the KICK's pages 64 + KD_* (64 SOUND .. 93 FX2), MORE's settings 96 + MR_*; the old parts 0..51 still
    answer, those gone read "". GLOBAL 0 SYNC 1 BREAK 2 SETUP 3 SCREEN; MIX 0 LEVELS 2 MASTER 3 DUCK 5 BRK MIX 6 CROSS; TRACK 4 BUILD 2 AFTER 6 SOUND 8 CHAIN; CHAOS 1 HOW MUCH 2 WHERE 3 FILL; FX 6 SPACE (`x_fx`: not the
    first slot's effect). Kind 4: the seven settings no page of the FM-1 turns any more (RATIO ATTACK RELEASE DUCK ATT, DRUMS SWING, KICK SWITCH). XMode.cpp's panels are rows of them (`RowOf`: address, title, which knobs).
  - *Mode FM-1*: the page row is the firmware's own tabs; the views by the new ones (ARP: EFFECTS 2, KEYS 1, MOTION 3; LIVE: SPLIT 5, CHAOS 4; SONG: DROP 6). SOUNDS' KICK / DRUMS / BREAK press EDIT alone until the label is the one asked (SEL + EDIT is the BREAK at once now), a drum by its tab. The small line of each card is the
    firmware's own sentence (`lb_part_t.say`, page.c `pg_sent`): no list of them to keep here. The layer CLICK is called HIT.
  - *Names* (`sy_kick_words`): a kick that MAKE made is called by its BASE and its DIRT ("TERROR + SOLID"), read back from its settings, OWN for a half turned by hand since; a new FM-1's KICK 12-20 are such ones (their save
    names the built-in under them: the manager called them 909, 909 DRIVE ..). The header, the kick's card, the manager. *A key's settings* (`lb_white_f`) are the page's: TIMING and REPEAT on KICKS'
    sixteenth, its slice elsewhere.
  - *FM-1 to VST to FM-1 loses nothing now*, byte for byte (coretest core/fm1_full.bak, core/fm1_own.bak: two backups made in the firmware's simulator, every kind of setting in them, the second with two breaks of the
    player's own; no kick of FLEXOR's in either; in CI): MOTEUR 2's settings, MID EQ, GLUE, KICK KEYS' banks, each pattern's own KICK and BREAK, the chains' ends, SPACE. **The released 0.9.136 loses them**: the
    VST must go out soon after the firmware. An FM-1 still on 0.9.137 takes a new kick sent to it (checked in its simulator): its lengths cut to its own, the kick in its place, everything else as it was.
  - *Projects of 0.9.134 to 0.9.136* open with everything they had (taken at first for ones of 128 breaks: their breaks' white keys, their splits and their kicks' LAB were lost; told apart by the length since, under LB_BIG in
    the firmware, 63933fdf). The VST keeps its own tracks (SONG › CHAIN), which the FM-1 no longer has.
  - *Checked*: coretest 93, both trips, lbtest, every page of both modes in pictures on Linux. Not yet: Windows, Mac, pluginval (the workflow's, on main), a real FM-1 on the cable, FLEXOR's hands.
  - *When the firmware is out*: the submodule on its tag's commit, main (a TEST), FLEXOR's word, then release; the site's VST pictures and page (the firmware's site_shots.sh does the FM-1's only), README's.
  - *The workflow run by hand on a side branch* (26 Dec 2026: `gh workflow run build.yml --ref next`) builds and checks Linux, Windows and the Mac and releases nothing (its packages are the run's artifacts). Its first run found that
    the library didn't link for Windows: the simulator's scan of every setting (the firmware's ui/studio.c, `edxscan`) forks; lbcore.c gives it a fork that says no (`lb_no_fork`), never asked. Before a push: the DLL here too
    (`apt-get install gcc-mingw-w64-x86-64-posix`, `core/build_core.sh OUT.dll x86_64-w64-mingw32-gcc`, 19 s).
  - *Trap*: a library written over in place while another copy of the plugin starts is a bus error (a picture tool of mine did it: not the plugin's): write it beside, then mv.
- **The FM-1 first, always** (FLEXOR, 24 Nov 2026: "synchroniser la VST et loaf breaker pour la fm1 ... toujours
  d'abord s'occuper de la fm1, me demander si il faut publier, et ensuite faire les modifs et possiblement la
  publication de la vst"): a change is made in the firmware (FLEXOR-R/loaf-breaker, dev, its TEST) first; then ask
  FLEXOR whether to publish it (his "publie": the firmware's release, as its CLAUDE.md says); then the VST: the
  `firmware` submodule moved to that commit (the released one: the loaf-vA.B.C tag's), the VST's own changes, pushed
  to main (a TEST), and published only if FLEXOR wants (`git push origin main:release`).
- **0.9.138, on the firmware 1.0.0** (26 Dec 2026, FLEXOR: "Publie absolument tout"): the submodule at loaf-v1.0.0. coretest brought up to it: SEL's K1-K4 are
  empty on a new machine (their framing is checked in `trip()`, on a save that has them), and core/fm1_full.bak is in the 1.0.0's format; core/fm1_own.bak stays
  an older firmware's save, to test the way up: the 1.0.0 turns ARP's KICK X2 / X4 / TRI into OCTAVE, SMASH, LOW CUT (their amounts, one TAKES bit, the
  layout's tag), nothing else differs. The window: the header's meters left of the X button (they were under it), ARP's BREAK / KICK word over the card's bar
  (it lay on OCTAVE). The site's pictures: 1400 x 850, English, taken again that day.
- **The VST's number is its own** (26 Dec 2026, FLEXOR: "Le firmware va théoriquement donc passer en 1.0 mais les vst non"): until 0.9.136 it was the
  firmware's (vst-vA.B.C = loaf-vA.B.C). `./version.sh`: the commit's vst-v tag, else the last one's patch + 1, or `./VERSION` if that is higher:
  **0.9.138** first (the firmware had a 0.9.137, and its 0.9.138 never went out), then 0.9.139 ... by itself; write a new minor or major in VERSION. The release's
  title and the zip's README.txt say which firmware is inside (`./version.sh firmware`: the submodule's loaf-v tag, FW_VERSIONS, else dev-1234567); on
  `release` a firmware never released stops the workflow at its first step. The numbers are worked out in each job: the Mac's finds the tag the Windows one made.
- **Publish only what changed** (27 Nov 2026, FLEXOR: "pousser juste le site internet, juste le firmware ou juste le VST
  quand ça a du sens. Il faut pas publier pour rien"): a firmware release that doesn't reach the VST (the site, the
  hub's card, the docs, the FM-1's own screen or flash) moves nothing here: no submodule bump, no TEST, no release. The
  VST goes out when its own code changed or the firmware's sound / menus / shared code did.
- CI `.github/workflows/build.yml`: main -> TEST (pre-release `vst-test`, replaced each push,
  LOAF-BREAKER-VST-A.B.C-testN-Windows.zip); release -> `vst-vA.B.C`. Core on Linux, plugin on Windows; INSTALL.txt as
  README.txt. The Mac version (27 Nov 2026, FLEXOR: "fais une version mac de la VST et publie la"): the job `mac`
  (macos-latest), at each release and when run by hand (Run workflow; on main its zip goes into the TEST too), never
  at a plain main push (a private repository's Mac minutes count ten times): the core a universal liblbcore.dylib
  (build_core.sh `*.dylib`: arm64 + x86_64, macOS 11 on; its coretest run there: core/lbsnap.c keeps the state from
  the Mach-O image's writable segments, the *_CONST ones left out as ELF's RELRO), the plugin universal by JUCE (VST3,
  AU, Standalone .app), the dylib in each bundle's Contents/MacOS, the bank and its index in Contents/Resources (Core.cpp
  finds both there), everything signed ad hoc (no Apple account: not notarized, the player runs `xattr -cr` once,
  INSTALL_MAC.txt as README.txt), lbtest and auval; LOAF-BREAKER-VST-A.B.C-Mac.zip beside the Windows one (a
  release made again: `gh release upload --clobber`). Untested on a real Mac by Claude: FLEXOR's friend reports. Private repo: Actions minutes are limited (Windows counts double): don't push trivial changes one by
  one.
