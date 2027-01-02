# Wild 0.5.2 - experimental FM-1 firmware

**0.5.2: Choose where the clock comes from.** GLOBAL's Scene page, KNOB 2 (Clock): **Auto** (the default) follows the first one that sends clock and ignores the other until it has been quiet for half a second, so a computer on USB and a Force on the MIDI IN socket no longer fight. **Internal** ignores every clock, Start and Stop (the FM-1 keeps its own tempo). **USB** and **TRS jack** follow only that one. Notes and knobs still come in from both. It is saved with the song and its presets.

**0.5.1: Let drum hits ring together.** Select a drum, press LFO until Routing appears and turn KNOB 2
to enable Overlap. Try a Ride first. The four drum tracks can then share up to eight voices,
with the 303 on its own. Leave Overlap off for the original retrigger behaviour. Older projects
open with it off. See [the manual](docs/MANUAL.txt) for Audio Load and compatibility details.

**0.5.0: Stems over USB (not tried on an FM-1 yet).** Setup's KNOB 4 (USB) has a new setting, **Stems**: the FM-1 becomes an eight-channel sound card, each part on a channel of its own. 1-3 are drum tracks 1-3, 4 the 303, 5-6 drum track 4 in stereo (put Gen there), 7-8 the delay and reverb. While a glitch or a LIVE effect plays, the whole mix goes through it out on 7-8 and the other channels are silent, so the sum stays right. Glue and the Hi/Lo Cut are off meanwhile: the mix is the computer's to finish.

**0.4.1: A Novation Launchpad on the USB port too (not tried on one yet).** Setup's KNOB 4 (USB) now says **Pads**: an AKAI Fire or a Launchpad, the first one included, on a powered hub. On the Launchpad two rows are a track (steps 1-8 and 9-16), four tracks; the right buttons mute and select (a step held: its pitch up and down), the top ones the rows, the bars, play, stop and a new pattern; lit in red, green and amber.

**0.4.0: An AKAI Fire on the USB port (not tried on a Fire yet).** Setup's KNOB 4 (USB) has a third setting, **Fire**: the FM-1 becomes the host of an AKAI Fire on a USB hub with its own power supply (the FM-1 gives no power on its port). The pads are four tracks' steps for the bar shown (PATTERN DOWN: tracks 2-5, the 303 at the bottom), lit in the tracks' colours with the playhead; SOLO mutes the row's track; the knobs are the page's; PLAY, STOP, REC, GRID < > the bars, PATTERN a new pattern, BROWSER + a top pad a bank. Every start is the computer's port again (updates), and meanwhile there is no USB audio or MIDI to a computer: send the Force's clock to the MIDI IN socket.

**0.3.64: Attack on the drum tracks.** ENV's Sound page, KNOB 1 (where Deviance was): Own is the sound as drawn; turned up, every hit swells in slower, from a few milliseconds (a softer hat) to 400 ms (a percussion that breathes in like a pad). The sound still reaches its full loudness and length: it starts to fade only once it is in.

**0.3.63: Ride and Wind, two new kinds of sound.** Ride is rides and cymbals for fast techno, after a drum machine's cymbal: six metallic square waves and noise, the highs dying first (a ride, a crash that blooms in, or a short bright metal). Wind is the start of a blown note, flute, reed or brass: a breath, a chiff and the tone swelling in, tuned to the 303's key. On the Kind knob after Rumble; Gen is still last.

**0.3.62: No whistle from a 303 with every knob up.** With Cutoff, Resonance, Env Mod and Accent all high, the filter could break into a whistle around 11 kHz that sounded like aliasing; the diodes in the filter now bend less when it opens that far. Below that (most of the knobs' range) the 303 sounds exactly as before, and it takes no more Audio Load.

**0.3.61: No clicks between effects.** Switching from one effect key to another, letting go, and the beat repeats going round now crossfade (about 6 ms) instead of cutting, also for Chaos's glitches.

**0.3.60: Effects at your fingertips.** With SEQ off (LIVE), white keys 1-5 play the five sounds (the four tracks and the 303) and white keys 6-16 are eleven effects on the whole mix, on while you hold the key: Repeat 1/16, Repeat 1/8, Roll 1/32, Reverse, Tape stop, Low-pass, High-pass, Gate, Crush, Echo and Wash. Let go and the effect ends on the next sixteenth, or the next eighth, quarter or bar (Controls page, KNOB 4: FX release). A key lights while its effect plays, also when Chaos plays it: Chaos now brings the new effects too, in bars 4 and 8. Inspired by PlayLoop FM.

**0.3.59: Played from an AKAI Force (or any MIDI clock).** On the clock Wild now stays in phase with the ticks, not just their tempo, so it no longer drifts away over a long set. Song Position and Continue start where the Force is. Notes C0-E0 mute tracks 1-5 (CC 80-84 too) and notes C-1 to G-1 switch banks 1-8. MIDI Time Code is not needed: the clock carries both the tempo and the place.

**0.3.58: A lighter screen.** The tracks are drawn row by row and only where something changed, so the screen keeps up in heavy passages; on battery the USB check no longer stops it for a moment each second.

**0.3.57:** Unmuting a track no longer selects it; SEL + its mute key does.

**0.3.56: Fill and Notes start where your pattern is.** On a pattern made by hand the knob first jumps to its real % (a kick on every quarter: 25), then turns from there.

**0.3.55: Fill and Notes come back.** Turned up and down again (or down and up), the pattern is exactly the one you started with: the hits that came go again, the ones that went come back.

**0.3.54: Fill and Notes play the intensity, live.** Less is gone. Turning Fill (drums, now KNOB 2 on the Pattern page, where the 303's Notes is) or Notes adds or takes away hits at once, by chance, towards that %. A pattern made by hand counts as if it matched the knob: four quarters at Fill 80 fill slowly as you turn up, and nothing goes as you turn down until Fill reaches 25. A longer Bars repeats the pattern into the new bars at once.

**0.3.53: Gen, the first generative sound, now with Deviance and chords.** **Deviance is on the Track page (EDIT, KNOB 1) for every track**, and the 303's own Deviance page is EDIT's second (Banks the third). **SEL + black 5-9** selects that track. Gen's Noise is much quieter at its low end, and **Chords** (Gen's Track page, KNOB 2) moves its chords: Stab (techno stabs: another chord of the scale on a chosen offbeat for a sixteenth or an eighth, straight back), Pop (another chord for a bar or two now and then), Dub (the two traded on the steps) or Hold. On a Gen track up to 89 each
step moves the sound around its own, from 90 it wanders on from step to step. Its chords follow the
303's scale, from a single note to a ninth, and the intense side may move to another chord. Muted,
stopped or gone with a bank switch, it rings out instead of stopping short.
(From the Gen test builds:) **REC records the mute keys** (black 5 to 9), played back on their sixteenths. **A low-pass on every track** (the Tone page's KNOB 4; on a Gen track the Track FX page's
third knob): soft, 0 open, 100 at about 140 Hz. **And a new kind, Gen, the first generative sound.** On any one drum track (Tone page, Kind: Gen,
then NEW SOUND) a stereo sound that is made, not played: a chord in the 303's key, nothing below
~95 Hz. Each DNA is its own sound: saws, squares, organ, vowels, soft, buzz or glass; a full chord,
fifths, a drone or a ninth; held like a pad or struck like a stab. Its steps are energy, not hits: a step adds (by its strength), time takes
away, and it never goes silent until a bar has passed without one. It looks ahead in its pattern and
grows brighter before a busy part. Sound page: Complex, Movement, Spread, Noise; Tone page: Kind,
Inertia, Decay, DNA (NEW SOUND draws one). Noise 100 is 10 % of the sound, and it falls off steeply below. One Gen track
at a time. Audio Load's split has a G for it.
**0.3.49: banks that change in time.** Tracks of the same length can no longer drift apart (a length
turned, a pattern restored or a bank changed mid-bar used to put one off by some sixteenths): every
track counts its place from one clock. EDIT twice, the new Banks page: **Sync** (on) puts every track in
line with track 1 at a change of bank, track 1 going on untouched, and **Switch** (Now, 1, 4 or 8 bars)
makes a change of bank wait for the 1 of the phrase's next round. What sounds rings on into the new
bank. **Rnd len** is on the Rhythm page (HOME twice) as a %: how many new patterns get a length by chance.
**0.3.44:** room made for the generative sounds to come: the screen's tall parts are drawn in two
strips (they look the same), and undo keeps seven edits (two with automation; it kept nine). Nothing
else changes.
**0.3.43: the beat on the step keys, and clear one track.** The quarters (white keys 1, 5, 9 and 13;
in triplets 1, 4, 7 and 10) glow faintly when empty, so you can see where the beat is. A soft hit
lights dim, a strong one bright (the 303's notes stay bright). GLO + EDIT, and GLO + EDIT again to say
yes: the selected track starts over (no hits or notes, its settings at their defaults, 1 bar Fixed,
nothing by chance, its automation gone) while the others play on. Its kind, sound, mute and level
stay; Undo brings it back.

**0.3.42:** Rumble is a Kick effect, with no extra row or track selection.
Kick ENV cycles Sound, Tone, Rumble, Texture and Layer. NEW SOUND on the three
Rumble pages randomises only the effect. SELECT and OCT-/+ select the five main tracks.

**0.3.41:** Rumble swells softly to full envelope level on the eighth after its own
Kick. Duck defaults to 100 and NEW SOUND preserves your Duck setting.

**0.3.40:** Each Kick has a selectable Rumble child row, without steps. Select it
with SELECT or open its ENV pages; NEW SOUND changes only the layer. Three ENV pages
provide level, tail, colour, drive, duck, width, movement, shape and mute. The layer
now smears actual kick audio rather than adding a separate pitched oscillator.
Global FX moved to GLO, with defaults Reverb 30 / Delay 50 / Filter 100 / Drive 100.

**0.3.39:** Introduced assignable SELECT/ALGORITHM (default Track/Page). Its first
Rumble prototype is replaced by the per-kick effect in 0.3.40.

**0.3.38:** The 303's Notes sets an exact percentage of its playing steps, rounded
to the nearest note. Inactive steps hold pitch, accent and slide for live activation.

**0.3.37:** Fill and Less set drum pattern density as percentages, so it follows the track length.

**0.3.35:** Rumble no longer clicks when a new note or a kick cuts it off.

**0.3.34: a new kind of sound, Rumble.** A techno rumble for any of the four drum tracks (Sound
page, Kind, then NEW SOUND): heavy but not muddy, at the kick's pitch, ducked by every kick so it
pumps in between the beats.

**0.3.33: the song list keeps itself.** The slots a song's extra banks and automation take are no
longer on the list, so nothing can be saved over them and they don't look like free places; the
header counts the free slots. On the list, SEL copies a song (SEL again on a free slot), HOME deletes
it (HOME again: yes), and GLO + HOME erases every saved song (GLO + HOME again: yes).

**0.3.32: eight banks with undoable copying.** Tap and release SEL, then white key 1-8:
switch banks (an empty bank becomes a copy). Hold SEL while pressing the key: copy the playing
bank there, replacing its contents, and switch to it. Copies include automation. White key 16
still creates Chance; select the current bank to leave Chance. Tap SEL again to cancel selection.
Bank switches and overwrites are undoable together with edits. The bounded journal holds up to
9 ordinary edits without automation, 3 with automation, or 2 full bank copies; mixed history varies.
Old songs using banks 9-12 are protected from loading/overwriting: use 0.3.29 to reorganise those first.

**0.3.31:** Drive on the acid line no longer clicks at the start of every note (clearest on a
clean bass, such as a sine).
**0.3.30: newer FM-1s.** Units sold since autumn 2026 have another flash chip (UC25HQ80); Wild now
saves and updates on those too, and the rescue accepts them. Not yet tried on such a unit.
**0.3.29:** clear all (GLO + HOME twice) starts from nothing: no hits or notes, every track 1 bar
Fixed, and every chance (Loose, Chaos, Motion, Evolve, Deviance, Dynamics, the 303's Chaos) at 0.
**0.3.28: songs keep their banks.** A preset is a song: saving it saves all its banks and their
automation, and loading it brings exactly those, never another song's. A song with many banks takes
more slots ("in 001" on the list). GLO + HOME clears all (asked; GLO + HOME again says yes): every bank and all
automation, saved songs kept. GLO + REC erases the selected track's automation.
**0.3.27:** SEL alone goes back to bank 1. SEL mode (A/B, Copy) is gone from the Scene page: the
banks do that now.
**0.3.26: automation.** REC, turn knobs while it plays, REC again: the moves loop with the phrase.
Turned by hand a knob is yours, and a second after you let go the automation takes it back. REC held
and a knob turned erases its automation; so does a new pattern on its track. Each bank has its own.
**0.3.25: twelve banks.** Hold SEL and press white key 1-12: a whole setup of its own (patterns,
sounds, effects, settings) comes in at once, with the tempo kept. Key 16: a new scene by chance at
each press. Undo is 6 steps now (it was 12) to make room.
**0.3.24:** a drum track on Rnd len Fixed plays its Bars: a new pattern no longer keeps a length
drawn earlier, or the one a loaded project had before Bars was turned.
**0.3.23:** the battery in the header, with how much is left in % (a lightning bolt on USB power).
**0.3.22:** any button but PLAY, SEL and REC leaves the mixer and Audio Load. GLO + black 10
makes new patterns on all tracks (was REC), GLO + black 11 new sounds on all tracks.
**0.3.21:** a soft drum hit (the step keys' second press) is velocity 50, was 64, and shows a shade
dimmer on the screen.
**0.3.20: the 303 on Open303's own voice:** its filter, saw and VCA as X0X's, with Wild's touches
on top (diodes that bend, a bowed saw, accents that build up, a VCA that rounds them, a slow drift).
Closer to a real 303, and its render about 12 % lighter.
**0.3.18: the 303 calibrated as Open303 measured a real one:** its knobs over the 303's own ranges
(cutoff 314 Hz to 2.4 kHz, decay 200 ms to 2 s), Env Mod's measured curve, the 303's quick slide, its
VCA (an accent much louder, a quick release) and the filters around its ladder; Open303's square.
**0.3.19:** the phaser, flanger, chorus and ring modulator without the bitcrusher-like grit on
bass and kicks, and flanger and chorus tails that stay clean as they fade.
**0.3.17:** Tune (drums and 303) and Pitch (drums) move a semitone every two detents and no
longer speed up on a quick turn: a sound walks up or down the notes instead of jumping.
**0.3.16:** operators that are off or have died away no longer cost render time; the drum
effects run a block at a time. Same sound, a little lighter.
**0.3.15:** the audio is rendered 6 ms further ahead (17 ms): peaks when many hits land at once no
longer drop out.
**0.3.14:** Audio Load (GLO + OCT+) shows the render's split: drums, 303, sequencer and FX, master.
**0.3.13: lighter to run, the same sound:** the audio's hot loops and their tables run from RAM
instead of through the flash's cache, and the filters no longer divide every sample. Lower Audio
Load, nothing taken away.
**0.3.12: a more analogue 303:** its saw bowed as the 303's, its filter sweeping smoothly every
sample, a VCA that rounds loud accents, and a slow drift of a few cents and a few per cent of cutoff.
**0.3.5: the 303 oversampled** (its oscillator and filter at 2x): less grit with the resonance up
and the cutoff open, about 5 % more Audio Load. **0.3.3:** no click from the Glue.
**0.3.4: drums that wander off:** a drum track's Deviance from 90 (the knob reads Wander) moves the
sound itself a little at every sixteenth, never back: out of its kind in about 128 bars at 90, 8 at
100. Up to 89 Deviance is as before.
**0.3.0 - 0.3.2: the 303's own Deviance** (the acid line's own ENV page, KNOB 1): cutoff, resonance,
Env Mod and Decay played as by a hand, following how hard the drums sound and how busy they are,
taking a break of about eight bars when it has played hard a while; turn one of them yourself and
Deviance rests until 2 s after your last turn. And a
**Major** scale for the acid line. 0.2.1: Drive without the aliasing-like grit, and a cleaner 303
square. 0.2.0: the 303's diode ladder filter, and 303 waves (Original / All) on GLOBAL's Scene page.
The diode ladder takes about 20 % more time for the acid voice: check Audio Load (GLO + OCT+) on
the FM-1. GLO + OCT- toggles the mixer; any button but PLAY, SEL and REC closes either. 0.1.0 failed hardware startup; 0.1.1 and later fix it.

Wild is a separate n001se 1.7.1 fork for the M-VAVE FM-1. It keeps the five
tracks, musical Chaos, controls, MIDI and 303 behavior, and renders continuous
PCM ahead of playback in memory. No audio files are written by the firmware.
The first renderer retains the existing 303, drums and effects. Independent
phrase sound evolution and additional sound models are future work.

- Source base: Saintpid/n001se commit b3a4ac2 (1.7.1).
- Repository: https://github.com/Saintpid/Wild
- Installable package: build/Wild-0.5.2.fwsc, identity FM-1_904.
- USB name: Wild FM-1. Screen: Wild 0.5.2.
- [Architecture, results and remaining hardware checks](docs/WILD_ENGINE.md).
- [Original request](docs/WILD_SPECIFICATION.txt). Wild overrides conflicting
  product names in that document.

With Linux/WSL prerequisites from BUILDING.md, the locally downloaded tools:

```sh
JIELI_TOOLCHAIN=build/jieli/toolchain AC79_SDK=build/sdk python3 tools/build.py --release 0.5.2 --id 904
AC79_SDK=build/sdk CC=gcc sh tests/run_tests.sh
```

The stable test alias build/Wild.fwsc is identical to the versioned package.
Physical FM-1 timing, audio and installation remain untested. Internal C names
and the documentation below are inherited from n001se; historical status and
release names below do not describe Wild's current verification status.

---

# n001se: FM percussion that never sounds the same, for the M-VAVE FM-1

n001se is a custom firmware for the **M-VAVE FM-1** that turns it into a random FM drum machine with
an acid line, for live sets. The idea comes from Beatsurfing RANDOM: minimalism with chance. Five
tracks, every hit a little different, patterns that appear by themselves and effects that move. It
must never get cluttered.

![Playing](docs/img/playing.png) ![Bar 4 counts big](docs/img/phrase.png) ![A knob turned](docs/img/fx.png)

> **Status: 1.4.0.** 1.3.1 is tested on the FM-1; 1.4.0's new acid line is tested in the simulator.
> Install at your own risk. The platform is FiMba-1's, unchanged: the chip's own update mode cannot be
> overwritten, the firmware falls back to a safe mode if it does not start, and the original firmware
> can always be put back (see [Install](#install)).

**The full manual:** [docs/MANUAL.txt](docs/MANUAL.txt). It has every button, page, parameter and MIDI
command.

## What it sounds like

- **Four FM drums** (tracks 1ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Â¦ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ4): four operators in eight algorithms, noise and a resonator. Every
  hit varies around the sound's base (Deviance); from 90 the base itself wanders off, slowly, into
  something else (Wander). A new sound is drawn from a kind: kick, snare, hat,
  perc, click, metal, clap, rumble, ride or wind, and perc, click and metal land in a random octave. A
  rumble is a techno rumble: a kick's tail, driven and kept low (high-passed into its drive, low-passed
  after), at the kick's pitch, ducked by every kick so it pumps in between. A ride is a ride or a crash: six
  square waves at a cymbal's ratios and noise, darker as it rings (its low-pass closes). A wind is the start
  of a blown note (flute, reed or brass): a breath at once, a chiff, the tone swelling in, drawn onto
  the 303's key.
- **An acid line** (track 5) after the TB-303: saw, square, pulse, tri, sine or duo through a model
  of the 303's diode ladder filter (Open303's TeeBeeFilter, its diodes bending a little), calibrated as [Open303](https://sourceforge.net/projects/open303/) (Robin Schmidt) measured a
  real 303: the knobs over the 303's ranges, Env Mod's measured curve, the 303's gate, slide (60 ms),
  accent (much louder, a sweep that builds up, weak on a slid note), its VCA, the filters around the
  ladder and its square; a saw whose ramp bows a little as the 303's, a VCA that rounds loud accents, and a slow
  analogue drift (a few cents of pitch, a few per cent of cutoff). Its own sequencer draws musical lines: the rhythm first, a motif
  that repeats, notes from the scale (minor, phrygian, dorian, pentatonic, blues, harmonic minor or
  major), octaves, accents and slides where they move the line. Its Chaos takes it from those rules
  to pure chance. Its **Deviance** plays its cutoff, resonance, Env Mod and Decay by itself, after the
  drums: harder and busier drums take it to high resonance, a middle cutoff and more Env Mod, calm
  ones back, with slow sweeps of each knob's own speed, quick twists there and back on the beat and
  now and then a move against the rules; after playing hard a while it rests for about eight bars.
- **Patterns drawn at random:** each track loops over its own length (drums 1ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Â¦ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ8 bars, acid 1ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Â¦ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ4), so
  the tracks drift against each other. **Fill** (drums) and **Notes** (the 303), KNOB 2 on the
  Pattern page, are how busy: a new pattern fills that % of the steps, and turned they add or take away
  hits at once, by chance, so you play the intensity. On a pattern that doesn't match the knob (made by
  hand, or changed since the knob was turned) the knob first jumps to the pattern's own %, then moves
  from there. Turned back, it comes back to
  where it started, the same hits (something new: a new pattern). **Bars** takes effect at once;
  longer, the pattern repeats into the new bars (1 bar to 2: bar 1 twice). Evolve now and then moves a hit when the
  loop comes round. **Rnd len** (Rhythm page) gives that % of a track's new patterns a length of
  their own (1-8 bars, now and then a bar short), else they play Bars. Every track counts its place
  from one shared clock, so tracks of one length stay together whatever you turn. Any track, the 303 too, can run in
  **triplets** (HOME twice, the Rhythm page, Grid): three steps to a quarter, 12 to a bar on white
  keys 1ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“12, drawn on the screen where they fall in time. New drum hits are mostly strong, the
  quarters most: each is strong or soft (the step keys' two strengths), and **Dynamics** (Rhythm
  page) spreads them from there.
- **Effects per track:** reverb and delay sends drawn per hit up to the level you set, a moving
  filter, a warm drive with even harmonics that does not raise the volume (anti-aliased), and a **modulation effect**
  per sound: phaser, flanger, chorus, ring modulator or tremolo, on the share of hits you choose.
- **Chaos** brings glitches: beat repeat, reverse and tape stop. They gather at the end of bars 4 and
  8 of the phrase, as fills into the next bar; elsewhere they are short, an eighth off the beat.
  **Mutate** swaps which tracks play, a quarter at a time, in the same bars, and always goes back.
  Each track can go **past** all three: on the **Routing** page (LFO, then LFO again) set its
  **Drift** to Bypass and it goes straight to the master and the Glue, untouched by the glitches,
  with its filter standing still and its mutes left alone (a **B** on its row). Space stays for all.
  **Space** lets the reverb move between rooms (small room to large hall) and the delay between
  lengths (dotted eighth, eighth, sixteenth, quarter), slowly: a glide takes 1ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Â¦ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ4 bars and each
  place is held for a while. The delay glides like an analog delay, so its repeats bend in pitch.
- **Master:** hi cut, lo cut, resonance and **Glue**, a light mastering chain that makes the mix
  tighter and more finished but not louder: a compressor in parallel (Glue mix) with a gentle
  transient expander, an EQ that leans the mix towards a pink slope with a little air, foundation and
  de-harsh (Glue EQ), an inflator (Color) and the width with the lows kept in mono (Width), on its own
  Glue page. After it there is always a limiter (ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¹ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚Â ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¾Ãƒâ€šÃ‚Â¢1 dBFS with the Glue on, ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¹ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚Â ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¾Ãƒâ€šÃ‚Â¢0.3 dBFS off).

## Live play in short

| Control | Does |
| --- | --- |
| **White keys** | The 16 steps of the bar shown (a track in triplets: keys 1ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“12, three to a beat). A press: empty ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ strong ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ soft ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ off (303: accent ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ plain ÃƒÂ¢Ã¢â‚¬Â Ã¢â‚¬â„¢ off). Lit: strong bright, soft dim, an empty quarter faint. Hold a step and turn for velocity and pitch (acid: note, accent, slide). In LIVE mode (SEQ off): see below |
| **Black 1 / 2** | Previous / next bar (both: follow the playback) |
| **Black 3 / 4** | Undo / redo, 7 steps, 2 with automation (within the bank) |
| **Black 5ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Â¦ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ9** | Mute tracks 1ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Â¦ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ5 |
| **Black 10 / 11** | New pattern / new sound on the selected track. With GLO held: on all tracks |
| **PLAY / SEQ** | Start/stop / switch SEQ and LIVE |
| **LIVE: white 1-5** | Play the sounds: tracks 1-4 and the 303 (its root, with an accent) |
| **LIVE: white 6-16** | Effects on the whole mix while held, lit while on: 6 Repeat 1/16, 7 Repeat 1/8, 8 Roll 1/32, 9 Reverse, 10 Tape stop, 11 Low-pass, 12 High-pass, 13 Gate, 14 Crush, 15 Echo (all into the delay, its tail rings on), 16 Wash (the same into the reverb). Repeat, Roll and Reverse start on the next sixteenth, the rest at once; one ring effect at a time (Repeat, Roll, Reverse, Tape stop: the last key wins), the others together. Let go: it ends on the next 1/16, or 1/8, 1/4, the bar (Controls page, GLOBAL, KNOB 4: FX release). The glitch memory holds 0.37 s, so Repeat is an eighth at most and Reverse plays the music backwards an eighth or a sixteenth at a time |
| **REC** | Automation: the knobs you turn while it plays are recorded (REC lit, its dot blinking in the header) until REC again; then they loop over 1, 2, 4 or 8 bars, in step with the phrase. A knob with automation has a red dot. Turned by hand it follows you, and the automation takes it back a second after. REC held + a knob: that knob's automation erased. A new pattern on a track erases that track's automation. GLO + REC: the selected track's automation erased |
| **GLO + HOME** | Clear all: asks, GLO + HOME again says yes. Every bank empty, all automation gone, bank 1 empty (no hits or notes, 1 bar Fixed, nothing by chance); saved songs kept |
| **SAVE / ARP** | Save / load a song, all its banks (64 slots). On the list: SEL copies the song (SEL again on a free slot), HOME deletes it (HOME again: yes), GLO + HOME erases all songs (GLO + HOME again: yes); any other button cancels that |
| **PRESETS** | Controls any parameter, Glue to start with |
| **SEL** | Alone: back to bank 1 (in bank 1 with a scene by chance playing: out of the scene) |
| **SEL + white 1ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“12** | The banks: each a whole setup (patterns, sounds, effects, settings), the tempo shared. An empty one starts as a copy of the one playing. While SEL is held the keys show them: lit = playing, dim = holds one |
| **Banks page (EDIT twice)** | **Sync**: at a change of bank every track in line with track 1 (which goes on as it is). **Switch**: Now, or wait for the 1 of the phrase's next 1, 4 or 8 bars (SEL and the waiting bank's key blink) |
| **SEL + black 5-9** | Select that track, a quick jump (SEL tapped first or held); nothing is muted |
| **SEL + white 16** | Chance: a new scene by chance at every press (the bank keeps its original) |
| **AKAI Fire** (Setup: USB = Pads, on a powered hub) | Pads: a row a track (tracks 1-4; PATTERN DOWN / UP: 2-5 / 1-4), a pad the step of the bar shown, as a white key (held: SELECT its pitch, the knobs the rest, as FL Studio's step edit). SOLO 1-4: the row's track muted. Knobs: KNOB 1-4; SELECT: turned the track, pushed the next page. GRID < >: the bar (SHIFT: follow the playhead; ALT: undo / redo). PATTERN: a new pattern (ALT: a new sound). BROWSER held + top pad 1-8: that bank. PLAY, STOP, REC |
| **Novation Launchpad** (Setup: USB = Pads, on a powered hub; the first one, S, Mini) | Pads: two rows a track (steps 1-8, 9-16 of the bar shown), four tracks (down / up: 2-5 / 1-4), as white keys. Right buttons: upper the pair's track muted, lower selected; a step held: its pitch up / down. Left / right: the bar (MIXER: undo / redo). SESSION: PLAY (MIXER: REC). USER 1: stop. USER 2: a new pattern (MIXER: a new sound). MIXER held + top pad 1-8: that bank |
| **USB stems** (Setup: USB = Stems) | 44.1 kHz, 16 bits, eight channels: 1 drum 1, 2 drum 2, 3 drum 3, 4 the 303, 5-6 drum 4 (stereo), 7-8 delay and reverb, or the whole mix while a glitch or LIVE effect is on. Gen on tracks 1-3 is mono. Before Glue and Hi/Lo Cut, both off. MIDI and updates work as before; changing the setting reconnects the USB port (stop the DAW first) |
| **MIDI from a Force** | On the MIDI channel set (Setup): C-1 to G-1 bank 1-8, C0-E0 mute track 1-5 on/off, CC 80-84 track 1-5 muted (64 and up) or not; the clock sets tempo and phase, Song Position and Continue the place; whose clock: Scene page, KNOB 2 (Auto, Internal, USB, TRS jack) |
| **HOME EDIT ENV FX LFO GLOBAL** | The pages. Press again for the button's next page |

In bars 4 and 8 of the phrase the beats 1ÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã‚Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã¢â‚¬Â¦ÃƒÂ¢Ã¢â€šÂ¬Ã…â€œ4 count big over the sequencer, so it is easy to place
breaks. When you turn a knob, the parameter's name and value show big. A quick turn moves most
knobs further; Tune and Pitch always move a semitone every two detents.

Over USB the FM-1 shows up as **n001se FM-1**: MIDI in and out and an audio input (stereo, 44.1 kHz)
that you can record straight into your computer.

## Install

The ready-built firmware file (`.fwsc`) is handed out on the author's Patreon. You can also build it
yourself from this source, see [Build and test](#build-and-test).

Install the file with M-VAVE's **M-UPGRADE**. First download M-VAVE's original firmware (FM-1 V15,
"PC Firmware" at m-vave.com/download) so you can always go back. It can also be installed from
FiMba-1's web page <https://jadamsowers.github.io/fm1-fimba/#install> in Chrome or Edge ("Or a
firmware file"), or from the command line: `python3 tools/fm1_install.py n001se.fwsc`.

To switch between Wild and NB303 (or any FM-1 firmware file) in either direction, whatever the
version number, use **FM-1 Switch** (`tools/fm1_switch.pyw`): a small window that lists the `.fwsc`
files beside it, shows what the FM-1 runs and installs the one you pick. M-UPGRADE only takes a
higher number than the one installed. If the FM-1 seems bricked, **Check FM-1** tells which state it
is in and what to do. **RescueÃƒÂ¢Ã¢â€šÂ¬Ã‚Â¦** puts M-VAVE's stock firmware back on an FM-1 whose firmware no
longer starts, through the chip's own update mode (Windows and Mac, no extra hardware, a backup of
the whole flash first; see [BUILDING.md](BUILDING.md#fm-1-switch-installer-app)). `tools/build_switch_exe.bat` makes `FM1-Switch.exe` on
Windows. For the Mac, `tools/export_switch_mac.cmd` sends the sources to the synced Mac Export
folder, and on the Mac `Build_FM1Switch_Mac.command` (double-click) builds `FM1-Switch.app` and its
DMG with `tools/build_switch_mac.sh`. Without a signing identity the app is unsigned: the first
time, right-click it and choose Open.

## Build and test

The details are in [BUILDING.md](BUILDING.md) (JieLi's Linux toolchain and three files from the AC79
SDK).

```
tests/run_tests.sh      # the engine, the platform and the whole app in the simulator
./build.sh              # build/n001se.fwsc
```

**The simulator** (`build/host/n001se_host SCRIPT OUTDIR`) runs the whole firmware on a computer from
a script (`tests/scenarios/*.kal`): screenshots, audio and MIDI come out. The pictures here are its.

## Family tree and thanks

n001se stands on a chain of open firmware for the FM-1:
[Felucca](https://github.com/hugelton/Felucca) (Leo Kuroshita, HÃƒÆ’Ã†â€™Ãƒâ€ Ã¢â‚¬â„¢ÃƒÆ’Ã¢â‚¬Â ÃƒÂ¢Ã¢â€šÂ¬Ã¢â€žÂ¢ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â¼gelton Instruments) made the FM-1
programmable; [X0X](https://github.com/charlesvestal/fm1-x0x) and
[FoMni](https://github.com/charlesvestal/fm1-fomni) (Charles Vestal) built other instruments on that
platform and added the simulator; [FiMba-1](https://github.com/jadamsowers/fm1-fimba) (Adam Sowers)
is the kalimba n001se is built from. The platform, the updater, the safe mode and the simulator are
theirs. The sound engine, the sequencer, the effects and the interface are n001se's.

## License

GPL-3.0-only, like the whole chain. See [LICENSING.md](LICENSING.md). "M-VAVE" and "FM-1" are
trademarks of their owners; n001se is independent and not affiliated with them.
