// What each setting does, in one sentence (29 Dec 2026): the core has one for a page and for some values, so every knob of a drum's LAB said "THE LAB: A DRUM MADE
// PART BY PART" and every knob of an effect "PICK AN EFFECT FOR THIS SLOT". From the FM-1's manual and its code (firmware/app/dsp). WinSheets.cpp fails when a
// setting of a sheet has none.
#include "Controls.h"

namespace win
{
namespace
{
struct Say { int page, k; const char* s; const char* name = nullptr; };     // (name: only when the knob is called so now)
const Say KICK[] = {
    { 64, 0, "A whole kick, ready made. OWN is yours, as it was." },
    { 65, 0, "What sounds: the kick's SUB, PUNCH and HIT. OWN is yours." },
    { 65, 1, "What is done to it: drive, disto and the rest. OWN is yours." },
    { 65, 2, "The whole kick darker, or rawer." },
    { 65, 3, "Another throw of the dice; back, the one before." },
    { 64, 1, "What the low end is made of." }, { 64, 2, "What the thump over the sub is made of." }, { 64, 3, "What the very first moment is made of." },
    { 66, 0, "How loud all twenty kicks are." },
    { 66, 1, "How far the twenty kicks are brought to one loudness." },
    { 66, 2, "The level MAKE gave this kick." },
    { 66, 3, "How loud this kick is, it alone." },
    { 68, 0, "How loud the hit is: the very first moment." },
    { 68, 1, "How high the hit sounds." },
    { 68, 2, "How long the hit rings.", "DECAY" },
    { 68, 2, "How much of the hit is played.", "LENGTH" },
    { 68, 3, "From a click to a burst of noise.", "TONE" },
    { 68, 3, "How far the kick steps back under the hit.", "DUCK" },
    { 69, 0, "How loud the punch is: the thump over the sub.", "LEVEL" },
    { 69, 0, "How far down the pitch bends.", "DEPTH" },
    { 69, 1, "The note the punch lands on.", "PITCH" },
    { 69, 1, "How high the punch starts.", "HEIGHT" },
    { 69, 2, "How long the punch lasts.", "DECAY" },
    { 69, 2, "How long the fall takes.", "TIME" },
    { 69, 3, "Drive on the punch alone.", "DRIVE" },
    { 70, 0, "How loud the knock beside the hit is." },
    { 70, 1, "What the knock is made of." },
    { 70, 2, "How high the knock sounds." },
    { 70, 3, "How long the knock lasts." },
    { 71, 0, "How loud the sub is." },
    { 71, 1, "The sub's note. With NOTE set, it turns that note." },
    { 71, 2, "How long the low end lasts." },
    { 71, 3, "The sub's own drive: round, to growling.", "TONE" },
    { 71, 3, "The strength of this kind of sub: its edge, its tear, its speed.", "COLOUR" },
    { 72, 0, "How high the kick falls from." },
    { 72, 1, "How long it takes to fall: short is a snap, long is a boom." },
    { 72, 2, "The kick held on a note of the scale. FREE: on none." },
    { 72, 3, "The whole kick up or down, in semitones." },
    { 73, 0, "The sub's wave: a round sine, to a square." },
    { 73, 1, "How long it stays full before it fades: the long gabber boom." },
    { 73, 2, "One side of the wave driven harder: warmer." },
    { 74, 0, "How loud the low rumble behind the kick is." },
    { 74, 1, "How long the rumble rings on." },
    { 74, 2, "A bass that climbs between the kicks." },
    { 74, 3, "When it comes in after the kick." },
    { 75, 0, "How loud the dirty layer over the sub is." },
    { 75, 1, "The dirty layer's note." },
    { 75, 2, "How long the dirty layer lasts." },
    { 75, 3, "The dirty layer darker, or brighter." },
    { 76, 0, "What the tail does once the hit is over." },
    { 76, 1, "When the dirty body gives way to the clean sub.", "SPLIT AT" },
    { 76, 1, "How long the dirt takes to come up.", "DIRT RISE" },
    { 76, 1, "When the tail falls away.", "CHOP AT" },
    { 76, 2, "Drive on the tail alone." },
    { 77, 0, "Where the kick is cut. AIR: just before the next kick, at any tempo." },
    { 77, 1, "A filter that closes on the kick as it dies: how low it goes." },
    { 77, 2, "How long that filter takes to close." },
    { 77, 3, "What the dirt does up to the next kick, in the tempo. The sub stays where it is." },
    { 78, 0, "The tail chopped in time: how fast." },
    { 78, 1, "How long each piece is." },
    { 78, 2, "How long before the chopping sets in." },
    { 78, 3, "The low end kept on each kick of a roll. Heard only when the kicks roll." },
    { 79, 0, "Another kick's attack in the place of this one's: pick the kick." },
    { 79, 1, "When this kick takes over from that attack." },
    { 79, 2, "How long the two take to change places." },
    { 79, 3, "Listen to the attack alone, or to the tail alone." },
    { 80, 0, "The whole kick pushed: round at first, the long gabber kick past half." },
    { 80, 1, "The shape DISTO bends the wave with." },
    { 80, 2, "The sub driven alone, before all the rest." },
    { 80, 3, "How much of the second, harder distortion." },
    { 81, 0, "How hard the kick goes into DISTO's shape." },
    { 81, 1, "DISTO leaves the kick alone under this frequency." },
    { 81, 2, "DISTO's top: less of it, or more." },
    { 81, 3, "A whistle on top of the dirt: how high." },
    { 82, 0, "A third distortion, for the highs only." },
    { 82, 1, "The scream on the attack alone." },
    { 82, 2, "The highs whole on the hit, then falling away: the sub is left growling." },
    { 82, 3, "The highs scratch behind the sub, not over it." },
    { 83, 0, "An octave over the body, added before the dirt." },
    { 83, 1, "An octave and a fifth over it: hollow, squarer." },
    { 83, 2, "Two octaves over it." },
    { 83, 3, "Two octaves and a third over it: nasal." },
    { 84, 0, "An amp or a broken machine after the dirt, each with its own sound." },
    { 84, 1, "How far WRECK is pushed." },
    { 84, 2, "WRECK darker, or brighter." },
    { 84, 3, "How much of WRECK is heard over the kick as it was." },
    { 85, 0, "All that is under this frequency goes round the dirt and stays clean." },
    { 85, 1, "How loud those lows are." },
    { 85, 2, "A little drive for the lows alone." },
    { 85, 3, "How long the lows last. OPEN: as long as the kick." },
    { 86, 0, "One last clip, after everything." },
    { 86, 1, "How that last clip bends the kick." },
    { 86, 2, "LAST on the hit or on the tail. OFF: all along." },
    { 86, 3, "A clip just before the KICK EQ." },
    { 87, 0, "Which shape of the table, or anywhere between two." },
    { 87, 1, "How hard the kick goes into the shape." },
    { 87, 2, "The hit goes through another shape than the tail: how far away." },
    { 87, 3, "Which table of shapes." },
    { 88, 0, "The drive moves as the kick rings: more on the attack, or more on the tail." },
    { 88, 1, "How far the drive moves." },
    { 88, 2, "How long the drive takes to move." },
    { 88, 3, "What moves: the DRIVE, the DISTO, or both." },
    { 91, -1, "What this band of the MID EQ does." },
    { 101, 1, "An effect on the sub alone." }, { 102, 1, "An effect on the GRIT alone." }, { 103, 1, "An effect on the click alone." }, { 104, 1, "An effect on the 909 punch alone." },
    { 105, 1, "The dirt held up as the kick rings, or let go sooner." },
    { 105, 2, "The highs whole on the hit, then falling away as the kick rings." },
    { 106, 1, "How the pitch falls: smooth, straight, or all at once." },
    { 106, 2, "The kick slides from one step's note to the next: how long." },
    { 107, 1, "How the reverse bass climbs." },
    { 108, 1, "The 909 punch darker, or brighter.", "TONE" },
    { 109, 1, "A clean sine laid under the dirt." },
    { 109, 2, "This kick slides towards another one: how far." },
    { 109, 3, "The kick MORPH goes to." },
    { 110, 1, "A clip just before the KICK EQ." },
    { 110, 2, "How hard the kick goes into the CLIP." },
    { 110, 3, "How loud it comes out of the CLIP." },
    { 111, 1, "SCREAM leaves the kick alone under this frequency." },
    { 111, 2, "The scream starts from this frequency up." },
    { 111, 3, "The scream's top: less of it, or more." },
    { 112, 1, "The sub's own drive: round, to growling." },
    { 113, 1, "The dirt worked out twice as fine: cleaner highs, more CPU." },
};
// (the punch's own knob has two places, its kind's word on both)
const std::pair<const char*, const char*> PUNCH[] = { { "HANG", "How long it is held up high before it falls." }, { "FALL", "How softly the tone is let go." }, { "BODY", "How much of the sub's own fall is kept under it." },
                                                      { "FLOORS", "How many steps down." }, { "GRAIN", "How rough the hit is." } };
const Say SNARE[] = {
    { 2, 0, "How high the snare falls from." }, { 2, 1, "How long it takes to fall." },
    { 4, 3, "A short knock of the rim on the hit." },
    { 5, 0, "The wave the snare's body is made of." }, { 5, 1, "The second tone of its body: how far from the first." }, { 5, 2, "How long its body rings." }, { 5, 3, "How much of the second tone." },
    { 6, 0, "Its noise narrower, or wider." }, { 6, 1, "Its noise rings on a note: how much." }, { 6, 2, "The note its noise rings on." }, { 6, 3, "How long its noise lasts." },
    { 7, 0, "A clap laid on the snare: how loud." }, { 7, 1, "How high that clap sounds." }, { 7, 2, "How far apart that clap's hands are." }, { 7, 3, "How long that clap lasts." },
    { 8, 0, "How late that clap comes." }, { 8, 1, "That clap darker, or brighter." }, { 8, 2, "How many hands that clap has." }, { 8, 3, "That clap through the snare's drive, or clean over it." },
    { 12, 0, "The snare's note." }, { 12, 1, "Darker, or brighter." }, { 12, 2, "More body, or more noise and crack." },
    { 13, 1, "Which of that break's snares." },
};
const Say HAT[] = {
    { 2, 0, "How long the open hat rings." }, { 2, 1, "How loud the open hat is." },
    { 4, 0, "The wave the metal is made of." }, { 4, 1, "Its tones nearer, or further apart." }, { 4, 2, "Its tones a little out of tune: rougher." }, { 4, 3, "How many tones it is made of." },
    { 5, 0, "Only what is round this frequency is kept." }, { 5, 1, "A peak at BAND's frequency." }, { 5, 2, "Its highs out from here up." }, { 5, 3, "Its samples held: rough, digital." },
    { 6, 3, "A short high ping on the hit." },
    { 7, 0, "Its level trembles: how much." }, { 7, 1, "How fast it trembles." }, { 7, 2, "It opens dark on the hit, then thins out: how much." }, { 7, 3, "How long that takes." },
    { 12, 0, "How high the metal sounds." }, { 12, 1, "From metal to noise." }, { 12, 2, "Its lows out: thinner and thinner." },
    { 13, 1, "Which of that break's hats." },
};
const Say CLAP[] = {
    { 4, 0, "How many hands before the tail." }, { 4, 1, "How the hands follow each other." }, { 4, 2, "How long each hand lasts." }, { 4, 3, "The first hand softer, or louder." },
    { 5, 0, "Narrower, or wider." }, { 5, 1, "A peak on its note." }, { 5, 2, "A second band: where it is." }, { 5, 3, "How much of the second band." },
    { 6, 3, "A short low slap on the hit." },
    { 7, 0, "A low thump under the clap: how loud." }, { 7, 1, "The thump's note." }, { 7, 2, "How long the thump lasts." }, { 7, 3, "The clap's tail darker. OPEN: as it is." },
    { 12, 0, "How high the clap sounds." }, { 12, 1, "Darker, or brighter." }, { 12, 2, "How far apart its hands are." },
};
const Say DRUM[] = {                     // the three alike (their CRACK, GATE and MAKE are on another page each: by their names below)
    { 2, 2, "The quiet parts lifted, the loud ones held: longer, denser." }, { 2, 3, "A small room behind it." },
    { 11, 0, "A sound, ready made, or a hit of the break that plays. OWN is yours." }, { 11, 1, "How hard it is driven." }, { 11, 2, "How long it lasts." }, { 11, 3, "How loud it is." },
    { 12, 3, "The kind of drive." }, { 13, 0, "A hit out of a break, kept whatever break plays. OFF: the drum as it was." }, { 13, 2, "How long it lasts." }, { 13, 3, "How loud it is." },
};
const std::pair<const char*, const char*> LAB[] = {
    { "CRACK", "A burst of noise on the hit: how loud." }, { "CR TONE", "The crack darker, or brighter." }, { "CR TIME", "How long the crack lasts." },
    { "GATE", "The drum cut short, as by a gate: when." }, { "FADE", "How softly the gate shuts." }, { "HOLD", "How long it stays full before it falls." }, { "CURVE", "How it falls: fast then slow, straight, or it swells first." },
    { "STYLE", "The style MAKE throws a drum in. Nothing changes until MAKE is pressed." }, { "MAKE", "A new drum in that style, by chance." }, { "MUTATE", "This drum, a little different." },
    { "CLAP IN", "A clap laid on the snare." }, { "RESET", "All of the LAB back to nothing: the drum as before it." },
};
// the machine's pages: 100 x a + b; and 400 x its own four
const Say PAGES[] = {
    { 0, 0, "Each slice of the break cut shorter. OFF: whole." }, { 0, 1, "A filter on the break: left the highs go, right the lows." }, { 0, 2, "A filter on the snare, hat and clap: left the highs go, right the lows." },
    { 206, 0, "How loud the break's echo is." }, { 206, 1, "The time between two echoes." }, { 206, 2, "How loud the break's reverb is." }, { 206, 3, "How big the room is." },
    { 301, 0, "When the break is played higher or lower: its slices shorter and longer with it (SPEED), or their length kept." },
    { 301, 1, "How another break comes in: at once at the loop's end, or little by little." }, { 301, 2, "When a white key's slice starts: at once (OFF), or on the next slice." },
    { 301, 3, "The break's speed beside the kick's: the same, half, or double." },
    { 500, 0, "How loud the break is." }, { 500, 1, "How loud the kick is." }, { 500, 2, "How loud the snare, the hat and the clap are." }, { 500, 3, "How much of the effects is heard over the break as it is." },
    { 502, 0, "A compressor on everything: how hard it holds." }, { 502, 1, "The loudest it goes out. A peak is turned down there, never clipped." },
    { 502, 2, "The kind of the two filters, the break's and the drums'." }, { 502, 3, "A peak at the edge of those two filters." },
    { 503, 0, "How far each kick pushes the break down." }, { 503, 1, "How long the break takes to come back." }, { 503, 2, "What each kick pushes down: all, the break, the break but its snares, or its lows alone." },
    { 505, 0, "How loud the kicks inside the break are." }, { 505, 1, "How loud the snares inside the break are." }, { 505, 2, "How loud the hats inside the break are." }, { 505, 3, "When those three levels are heard." },
    { 506, 0, "Where a kick falls with a snare, how much of the kick's attack goes." }, { 506, 1, "How long the kick stays back." }, { 506, 2, "How long the kick takes to return." }, { 506, 3, "Which snare the kick makes room for." },
    { 802, 0, "The pattern the drop brings." }, { 802, 1, "The kick the drop brings." }, { 802, 2, "The break the drop brings." }, { 802, 3, "How loud the crash on the drop is." },
    { 804, 0, "How long the build before the drop is, in bars." }, { 804, 1, "What rolls faster and faster up to the drop." }, { 804, 2, "The break plays on in the build, or is rolled tighter and tighter." }, { 804, 3, "The silence just before the drop." },
    { 806, 0, "A filter that closes on the music through the build." }, { 806, 1, "How loud the noise that climbs with the build is." }, { 806, 2, "What is still heard in the GAP." }, { 806, 3, "The kick played in the build." },
    { 808, 0, "The chain in hand." }, { 808, 1, "Its step in hand." }, { 808, 2, "The pattern this step plays. EMPTY is passed over." }, { 808, 3, "What comes after the chain's last step." },
    { 900, 0, "How much of the effect in hand." }, { 900, 1, "What goes through the effect in hand." }, { 900, 2, "How fast CHOP, GATE and PAN go.", "RATE" }, { 900, 2, "How long DIVE and RISE take to get there.", "SWEEP" },
    { 900, 3, "On: a press switches an effect on, the next one off.", "LATCH" }, { 900, 3, "How RISE comes back down once let go.", "RETURN" },
    { 909, 0, "How much of the effect in hand." }, { 909, 1, "What goes through the effect in hand." }, { 909, 2, "The time of the effect in hand." }, { 909, 3, "On: a press switches an effect on, the next one off." },
    { 901, 0, "The eleven keys' functions, ready made, or yours." }, { 901, 2, "What this key does." }, { 901, 3, "What the keys R8, R16 and R32 roll." },
    { 902, 0, "The eleven keys' functions, ready made, or yours." }, { 902, 2, "What this key does with the layer held." }, { 902, 3, "What the keys R8, R16 and R32 roll." },
    { 1201, 0, "Two breaks in one loop, by turns." }, { 1201, 1, "The other break." }, { 1201, 2, "Whose turn it is, and when." }, { 1201, 3, "The other break at this one's bar, or at its own pitch." },
    { 1301, 0, "How many of the break's hits are swapped; past half, some backwards." }, { 1301, 1, "Some hits pitched, cut short, or both." }, { 1301, 2, "Some snares and hats rolled." }, { 1301, 3, "Another throw. The same number gives the same loop." },
    { 1302, 0, "A new throw every so many loops. OFF: always the same." }, { 1302, 1, "Which hits CHAOS may touch." }, { 1302, 2, "Where in the loop CHAOS may act." },
    { 1303, 0, "The move played at the end of a bar, with the break's own hits." }, { 1303, 1, "How often the fill comes. BY KEY: when its black key is pressed." }, { 1303, 2, "How long the fill is." }, { 1303, 3, "Where the fill falls." },
};
const Say REST[] = {
    { 0, 0, "How hard the COMP holds what goes over its level." }, { 0, 1, "How fast the COMP takes hold." }, { 0, 2, "How fast the COMP lets go." }, { 0, 3, "How fast the break gives way to the kick." },
    { 1, 0, "The snare, the hat and the clap round the four effects, or through them." }, { 1, 3, "The break up or down, in semitones. It is 0 each time you open." },
};
struct Fx { const char* effect; int page, k; const char* s; };
const Fx FX[] = {
    { "DRIVE", 0, 0, "How hard it is driven." }, { "DRIVE", 0, 1, "The shape it is driven with." }, { "DRIVE", 0, 2, "Darker, or brighter." }, { "DRIVE", 1, 0, "The shape it is driven with." }, { "DRIVE", 1, 1, "One side driven harder: warmer." },
    { "DRIVE", 1, 2, "The lows out before the drive." },
    { "CRUNCH", 0, 0, "Fewer bits: rougher." }, { "CRUNCH", 0, 1, "Fewer samples a second: duller, more digital." }, { "CRUNCH", 0, 2, "Drive before it is crushed." }, { "CRUNCH", 1, 0, "The highs out after it." }, { "CRUNCH", 1, 1, "A little noise that softens the steps." },
    { "EQ", 0, 0, "The lows up or down." }, { "EQ", 0, 1, "The mids up or down." }, { "EQ", 0, 2, "The highs up or down." }, { "EQ", 0, 3, "Where the mids are." },
    { "EQ", 1, 0, "Where the lows end." }, { "EQ", 1, 1, "The mids' band wide, or narrow." }, { "EQ", 1, 2, "Where the highs begin." }, { "EQ", 1, 3, "How loud it comes out." },
    { "COMP", 0, 0, "How hard the lows are held." }, { "COMP", 0, 1, "How hard the mids are held." }, { "COMP", 0, 2, "How hard the highs are held." },
    { "COMP", 1, 0, "The lows are held from this level up." }, { "COMP", 1, 1, "How much of what goes over is taken off the lows." }, { "COMP", 1, 2, "How fast the lows are held." }, { "COMP", 1, 3, "How fast the lows are let go." },
    { "COMP", 2, 0, "The mids are held from this level up." }, { "COMP", 2, 1, "How much of what goes over is taken off the mids." }, { "COMP", 2, 2, "How fast the mids are held." }, { "COMP", 2, 3, "How fast the mids are let go." },
    { "COMP", 3, 0, "The highs are held from this level up." }, { "COMP", 3, 1, "How much of what goes over is taken off the highs." }, { "COMP", 3, 2, "How fast the highs are held." }, { "COMP", 3, 3, "How fast the highs are let go." },
    { "FILTER", 0, 0, "Where the filter cuts." }, { "FILTER", 0, 1, "A peak where it cuts." }, { "FILTER", 0, 2, "LP keeps the lows, BP the middle, HP the highs." }, { "FILTER", 1, 0, "Drive before the filter." }, { "FILTER", 1, 1, "How steep it cuts." },
    { "FILTER", 1, 2, "The right side cuts higher than the left." },
    { "PUNCH", 0, 0, "A compressor for the hits: how hard." }, { "PUNCH", 0, 1, "Slower lets more of each hit through." }, { "PUNCH", 0, 2, "How long it takes to let go." }, { "PUNCH", 1, 0, "How much of what goes over is taken off." },
    { "PUNCH", 1, 1, "How much louder it comes out." }, { "PUNCH", 1, 2, "The lows under this don't make it work." },
    { "FLANGER", 0, 0, "How fast it sweeps." }, { "FLANGER", 0, 1, "How far it sweeps." }, { "FLANGER", 0, 2, "Sharper as it goes away from 0." }, { "FLANGER", 1, 0, "Where the sweep starts from." }, { "FLANGER", 1, 1, "The right side behind the left: wider." },
    { "FLANGER", 1, 2, "The sweep on the tempo, in place of RATE." },
    { "RING MOD", 0, 0, "The tone it is rung by." }, { "RING MOD", 0, 1, "Another tone on the right than on the left: wider." }, { "RING MOD", 1, 0, "The tone's wave." }, { "RING MOD", 1, 1, "RING: the tone takes the sound over. AM: the sound stays under it." },
    { "TREMOLO", 0, 0, "How fast its level goes up and down, on the tempo." }, { "TREMOLO", 0, 1, "How far down it goes." }, { "TREMOLO", 0, 2, "The two sides by turns." }, { "TREMOLO", 1, 0, "How it goes up and down." }, { "TREMOLO", 1, 1, "Its edges rounded." },
    { "REVERB", 0, 0, "How big the room is." }, { "REVERB", 0, 1, "The room brighter, or darker." }, { "REVERB", 0, 2, "How long before the room answers." }, { "REVERB", 1, 0, "The room narrow, or wide." }, { "REVERB", 1, 1, "The lows kept out of the room." },
    { "REVERB", 1, 2, "The room moves a little: less metallic." }, { "REVERB", 1, 3, "The echoes apart, or one smooth tail." },
    { "DELAY", 0, 0, "The time between two echoes." }, { "DELAY", 0, 1, "How many echoes." }, { "DELAY", 0, 2, "The echoes darker, or brighter." }, { "DELAY", 0, 3, "How much goes into the echo." }, { "DELAY", 1, 0, "The echoes from side to side." },
    { "DELAY", 1, 1, "The lows kept out of the echoes." }, { "DELAY", 1, 2, "The echoes step back while the break plays." },
    { "TAPE", 0, 0, "How hard the tape is hit." }, { "TAPE", 0, 1, "Its highs softer, its lows fuller." }, { "TAPE", 0, 2, "Its speed drifts: slow and wide." }, { "TAPE", 1, 0, "Its speed shakes: fast and small." }, { "TAPE", 1, 1, "How fast it drifts." }, { "TAPE", 1, 2, "The tape's own noise." },
    { "CLIP", 0, 0, "How hard it goes into the clip." }, { "CLIP", 0, 1, "The clip's corner round, or hard." }, { "CLIP", 0, 2, "The level it clips at." }, { "CLIP", 1, 0, "One side clipped more: warmer." }, { "CLIP", 1, 1, "How loud it comes out." },
};
const char* eq(int page, int k)          // the kick's three EQs
{
    if (k == 0) return page == 89 ? "Up or down before the dirt: what goes up is driven harder." : page == 90 ? "Up or down between DRIVE and DISTO: what DISTO bites on." : "Up or down after the dirt: what comes out.";
    return k == 1 ? "Where this band is." : page == 92 ? "This band wide, or narrow." : "This band wide, or narrow. All the way down: a shelf, all that is to one side of it.";
}
template <size_t N> const char* in(const Say (&t)[N], int page, int k, const juce::String& name)
{
    for (auto& s : t) if (s.page == page && (s.k == k || s.k < 0) && (s.name == nullptr || name == s.name)) return s.s;
    return nullptr;
}
}

juce::String settingSays(const XModel::Ad& a, int k, const juce::String& name, const juce::String& effect)
{
    const char* s = nullptr;
    if ((a.kind == 1 && (a.a == 13 || a.a == 14)) || (a.kind == 3 && a.a == 2 && a.b < 4)) {
        if (name == "MIX") return "How much of it is heard over the sound as it was.";
        for (auto& f : FX) if (effect == f.effect && f.k == k && f.page == a.c) return f.s;
        if (a.c == 2) return juce::String(k == 0 ? "How long the movement takes, on the tempo." : k == 1 ? "How far the setting moves. OFF: it stays still." : k == 2 ? "How it moves." : "The setting that moves.");
        return {};
    }
    if (a.kind == 1) {
        if ((s = in(KICK, a.a, k, name)) == nullptr && (a.a == 69 || a.a == 108)) for (auto& [n, w] : PUNCH) if (name == n) s = w;
        if (s == nullptr && a.a >= 101 && a.a <= 104) s = k == 3 ? "How much of it is heard." : name == "GAIN" ? "How hard it is driven." : name == "BITS" ? "Fewer bits: rougher." : name == "CUTOFF" ? "The highs out from here up." : name == "FREQ" ? "The tone it is rung by." : nullptr;
        if (s == nullptr && a.a == 92 && a.c == 4) s = "How loud the kick comes out of its EQ.";
        if (s == nullptr && (a.a == 89 || a.a == 90 || a.a == 92)) s = eq(a.a, k);
    }
    else if (a.kind == 2) {
        s = a.b == 1 ? in(SNARE, a.a, k, name) : a.b == 2 ? in(HAT, a.a, k, name) : in(CLAP, a.a, k, name);
        if (s == nullptr) s = in(DRUM, a.a, k, name);
        if (s == nullptr) for (auto& [n, w] : LAB) if (name == n) s = w;
    }
    else if (a.kind == 3) s = in(PAGES, a.a * 100 + a.b, k, name);
    else if (a.kind == 4) s = in(REST, a.a, k, name);
    return s != nullptr ? juce::String(s) : juce::String();
}
} // namespace win
