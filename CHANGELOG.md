# Changelog

A version is a `VERSION` change with its section below (CI checks the section is there). Firmware
files are not published here: the author hands them out. To build one yourself, see BUILDING.md; a
version's own build is `python3 tools/build.py --release X.Y.Z --id <BUILD_ID>` (M-UPGRADE takes only
a short identity, higher than the one installed).

## 0.5.2

Firmware identity FM-1_904. Choose where the clock comes from.

- GLOBAL's Scene page, KNOB 2 is the new Clock setting. It decides whose MIDI clock
  Wild follows, and whose Start, Stop, Continue and Song Position.
- Auto (the default) follows the first one that sends. While that one keeps sending,
  the other one's clock and Start/Stop are ignored, so a computer on USB and a Force
  on the MIDI IN socket can no longer fight over the tempo. After half a second of
  silence the other one may take over.
- Internal ignores every clock, Start and Stop: the FM-1 keeps its own tempo.
- USB follows only the USB port (a computer, or a controller on the port). TRS jack
  follows only the MIDI IN socket. Notes and knobs still come in from both.
- The setting is saved with the song and its presets, and kept when you reset to the
  defaults or clear everything. Project format 26 uses the last two reserved bytes;
  projects stay at 1920 bytes, and older ones load with Clock on Auto. Keep a backup
  before saving on 0.5.2 if you plan to return to older firmware.

## 0.5.1

Firmware identity FM-1_903. Optional overlapping drum hits and lower memory use.

- On a drum track, LFO > Routing > KNOB 2 turns Overlap on or off. With it on, older
  hits on that track can ring under the next. Up to eight drum voices are shared.
  The newest hit on each other track is protected when reclaiming an older tail.
  Under pressure the CPU guard reduces the limit to four and fades surplus layers.
- With Overlap off throughout the bank, Wild keeps its original six-voice allocation
  and retrigger behaviour. The 303 and Gen retain their own engines. Max hits, Chaos,
  Drift and Mutate still work as before.
- Audio Load shows active voices and limit, events excluded by Max hits and tails
  given up under pressure. The knob panel transfers only the changed area.
- Shorter modulation buffers, three physical PCM slots with the same lookahead,
  a constant-volume output path and less pitch calculation on drum voices.
- Project format 25 stores Overlap per track and bank in two reserved bytes.
  Projects stay at 1920 bytes. Older projects load with Overlap off. Keep a backup
  before saving on 0.5.1 if you plan to return to older firmware.

## 0.5.0

Firmware identity FM-1_902. Stems: every part on its own channel over USB. Tested in simulation only,
not yet on an FM-1, nor with Windows.

- **Setup, KNOB 4 (USB)** has a fourth setting, **Stems**: an eight-channel sound card, 44.1 kHz and
  16 bits, with no driver of its own. The computer sees it as "Wild FM-1 Stems".
- **The channels**: 1 drum track 1, 2 drum track 2, 3 drum track 3, 4 the 303, 5-6 drum track 4 in
  stereo, 7-8 delay and reverb in stereo. Put Gen on track 4 to have it in stereo; on tracks 1-3 it
  is mono.
- **Glitches and the LIVE effects** work on the whole mix, so while one plays the mix goes out
  through it on 7-8 and the other channels fade to silence, then back. Gate is on every channel
  instead, and Echo and Wash only add to 7-8.
- **Glue and the Hi/Lo Cut are off** in this setting, on the FM-1's own output too. Its soft clip and
  limiter aren't in the stems, so the sum is close to the FM-1's output but not the same.
- **Changing the setting reconnects the USB port** (under half a second): stop the DAW first.
- **The USB setting stays** when a song is loaded or everything is cleared.

## 0.4.1

Firmware identity FM-1_901. A Novation Launchpad on the USB port too, the first one (2009) included.
Not tried on a Launchpad yet.

- **Setup, KNOB 4 (USB)** now says **Pads** (it was Fire): an AKAI Fire or a Launchpad, on a USB hub
  with its own power supply. The screen says LAUNCHPAD CONNECTED.
- **Two rows a track, four tracks.** The upper row is steps 1-8 of the bar shown, the lower 9-16;
  a pad works like a white key (on, soft, off; the 303: accent, plain, off). The down arrow shows
  tracks 2-5 with the 303 at the bottom, up tracks 1-4.
- **The round buttons on the right**: the upper one of a track's pair mutes it, the lower one
  selects it, so the FM-1's knobs edit it. **With a step held they set its pitch**: upper up, lower
  down.
- **The top row**: left / right the bar (MIXER held: undo / redo), SESSION play (MIXER: REC), USER 1
  stop, USER 2 a new pattern (MIXER: a new sound). MIXER held with a pad of the top row: banks 1-8.
- **Lights in red, green and amber**: steps amber (bright strong, dim soft, red when muted), the
  playhead green, the selected track's quarters faint red.
- The Launchpad S and Mini (first versions) speak the same language and should work too.

## 0.4.0

Firmware identity FM-1_900. An AKAI Fire on the USB port. Not tried on a Fire yet: the first build
to test with one.

- **Setup, KNOB 4 (USB)** has a third setting, **Fire**. The FM-1's USB port then becomes the host
  of an AKAI Fire. The FM-1 gives no power on its port, so the Fire goes on a **USB hub with its own
  power supply**, and the hub on the FM-1. The screen says FIRE CONNECTED.
- **The pads are your steps.** Four rows, one track each (tracks 1-4; PATTERN DOWN shows 2-5 with
  the 303 at the bottom), sixteen steps of the bar shown. A pad works like a white key: on, a tap on
  a lit one makes it soft, then off (the 303: accent, plain, off). Held, as in FL Studio's step
  mode, **SELECT turns its pitch** and the knobs edit the rest: strength on a drum, accent and slide
  on the 303.
- **The lights follow Wild**: steps in their track's colour (bright strong, dim soft), the playhead
  walking over the pads, muted tracks faint, the LEDs by the rows red for muted, PLAY green while it
  plays.
- **SOLO 1-4** mute the rows' tracks, the **four knobs** are the page's KNOB 1-4, **SELECT** picks
  the track (pushed: the next page), **GRID < >** the bar (SHIFT: follow the playhead, ALT: undo and
  redo), **PATTERN** a new pattern (ALT: a new sound), **BROWSER** held with a top pad 1-8 a bank,
  and **PLAY, STOP, REC** what they say.
- While the port is the Fire's there is no USB audio or MIDI to a computer: send the Force's MIDI
  clock to the **MIDI IN** socket (TRS). Every start gives the port back to the computer, so updates
  always work.
- Another USB-MIDI keyboard or controller on the port plays Wild like MIDI in.
- The USB host is felucca-bsp's (from Melodee), under MPL-2.0.

## 0.3.64

Firmware identity FM-1_898. Attack on the drum tracks.

- **Attack** on the Sound page (ENV, KNOB 1, where Deviance used to be), for each drum track. At
  **Own** (all the way down) a sound starts as it was made. Turned up, every hit swells in slower:
  from a few milliseconds, which softens a hat or rounds off a click, to 400 ms, which turns a
  percussion hit into something that breathes in. The screen shows the time in ms.
- The sound still comes up to its full loudness and keeps its whole length: it only starts to fade
  once the attack is over. A sound with a lot of Ring can sound a little louder with a long attack,
  as the ring keeps building while it swells.
- It belongs to the track, not the sound: a new sound keeps it. It can be recorded as automation and
  set on the PRESETS encoder (Setup page) like the other knobs.
- Saved projects and songs load as before, every track's Attack at Own.

## 0.3.63

Firmware identity FM-1_897. Two new kinds of sound for the drum tracks: Ride and Wind.

- **Ride:** rides and cymbals for fast techno, made like a classic drum machine's cymbal: six metallic
  square waves and noise, dense and bright, the highs dying first so it gets darker as it rings out
  (about a second). Half of the new Ride sounds are a ride (a stick on top, longer), a third a crash
  (it blooms in over 10-30 ms, more noise, brighter), the rest a short, bright metal. Its new patterns
  sit on the eighths, mostly the off-beats.
- **Wind:** the first moment of a blown note, as on a flute, a clarinet or a horn: a breath of air at
  once, a short "chiff" from just above the note, and the tone swelling in, then gone. Each new sound
  is a flute (soft, airy), a reed (hollow, like a clarinet) or brass (brighter, a little buzz). It is
  tuned to the 303's key when you make it (the 303's root and Tune), and Pitch plays notes from there.
- On the Kind knob (the Tone page, KNOB 1) they come after Rumble: Kick, Snare, Hat, Perc, Click,
  Metal, Clap, Rumble, Ride, Wind, Gen. Gen is still last, two steps further on.
- Saved projects load as before.

## 0.3.62

Firmware identity FM-1_896. A 303 that stays clean with every knob up.

- With Cutoff, Resonance, Env Mod and Accent all high, the 303's filter could break into a harsh
  whistle around 11 kHz on the accents, louder than the note itself, heard as aliasing. Now it opens
  cleanly all the way up: the diodes in the filter bend less when it opens past about 5 kHz.
- Up to there (the knobs' usual range) the 303 is exactly as before, sample for sample. It takes no
  more Audio Load.

## 0.3.61

Firmware identity FM-1_895. No clicks when the effects change.

- Going from one effect key to another no longer cuts: the effect playing fades out and the new one
  fades in, about 6 ms each, on the beat as before. Letting go fades back to the music the same way.
- A Repeat or Roll going round no longer dips to silence at each round (that was a faint tick at every
  repeat, Chaos's too): the end of each round now runs into the start of the next.
- Reverse runs from one backwards piece into the next without a gap.
- A glitch that played a part of the music where an earlier repeat had paused the recording could jump
  there; that place is now smoothed over.
- Low-pass starting from nothing no longer pops; Gate opens and closes a little softer (about 3 ms).

## 0.3.60

Firmware identity FM-1_894. Effects you play with the keys.

- LIVE (SEQ off) is laid out anew. White keys 1 to 5 play the five sounds, one key each: tracks 1 to 4
  and the 303 (its root note, with an accent). Before, each drum sound took four keys and the 303 had none.
- White keys 6 to 16 are eleven effects on the whole mix. Hold a key and its effect plays; let go and it
  ends on the next sixteenth:
  6 Repeat 1/16, 7 Repeat 1/8, 8 Roll 1/32 (the last bit again and again), 9 Reverse (the music
  backwards, a piece at a time), 10 Tape stop (slows down to nothing and stays quiet until you let go),
  11 Low-pass (the sound closes in over a beat), 12 High-pass (the bass goes), 13 Gate (every sixteenth
  chopped in half), 14 Crush (lo-fi), 15 Echo (everything thrown into the delay; its tail rings on after
  you let go), 16 Wash (the same into a long reverb).
- FX release, on the Controls page (GLOBAL, KNOB 4): when a let-go effect ends. 1/16 (the default), 1/8,
  1/4 or Bar. With Bar you can tap a key and the effect plays to the end of the bar. Stopped, an effect
  ends when you let go.
- Repeat, Roll and Reverse start on the next sixteenth so they stay in time; the others start at once.
  Only one of Repeat, Roll, Reverse and Tape stop plays at a time: the last key pressed wins. The other
  effects can be stacked.
- An effect key lights while its effect plays. That includes the ones Chaos plays: Chaos now also brings
  Low-pass, High-pass, Gate, Crush, Echo and Wash in bars 4 and 8, from the third or fourth beat to the
  end of the bar. Tracks with Drift at Bypass stay out of Chaos's effects, but not out of the keys'.
- The glitches' memory holds 0.37 s of sound, and there is no more room in the FM-1. So a Repeat is an
  eighth at most, and Reverse plays the music backwards an eighth at a time at fast tempos and a
  sixteenth at a time at usual ones. Tape stop takes half a bar, or 0.7 s when that is longer.
- Effects are not recorded with REC and not reachable over MIDI yet.
- Inspired by PlayLoop FM (PerplexOn/playloop-fm, GPL-3), whose punch-in effects work the same way.

## 0.3.59

Firmware identity FM-1_893. Ready to be played from an AKAI Force (or any MIDI clock).

- On MIDI clock Wild now keeps in step with the ticks themselves, not just their tempo. Before, it took
  the tempo and then counted on its own, so over a long set it could slowly drift away from the Force.
  Now each tick says where the pattern should be, and Wild follows.
- Song Position: play the Force from the middle of a song and Wild starts at the same place in its
  patterns. Continue goes on from there (or from where it stopped); Start still starts from the top.
  Before, Continue started from the top too.
- Mutes from MIDI: notes C0 to E0 mute and unmute tracks 1 to 5, like the black keys 5 to 9. CC 80 to 84
  set them for a toggle button or a fader: 64 and up muted, below on.
- Banks from MIDI: notes C-1 to G-1 switch to bank 1 to 8, as SEL and a white key do, waiting for the
  Switch setting's 1 the same way. An empty bank is not made from MIDI; the screen says EMPTY.
- MIDI Time Code is not needed and is ignored: it is a time, with no tempo or beat. Send MIDI Clock to
  the FM-1 (on the Force: Preferences, Sync).

## 0.3.58

Firmware identity FM-1_892. A lighter screen.

- The sound always comes first, and the screen gets the time left over. In a heavy passage little was
  left, and the screen and the keys grew slow. The screen now costs much less (about 45 % less in the
  simulator): each track's row and the bar numbers below are drawn only when they change, each just
  once, and the next row is drawn while the last one is still being sent to the display. Before, the
  whole middle of the screen was drawn twice on almost every frame. It looks exactly as before.
- A knob's box over the tracks now fades out smoothly; before, it could hang a frame or two.
- On battery, with no USB cable, the FM-1 checked for one every second and stopped the screen and the
  keys for 25 ms each time. It still checks, without stopping them.

## 0.3.57

Firmware identity FM-1_891.

- A track you unmute (black 5 to 9) no longer becomes the selected one: you stay on the track you are
  editing. SEL + a mute key selects a track, as before.

## 0.3.56

Firmware identity FM-1_890. Fill and Notes start from the pattern you have.

- Turning Fill or Notes on a pattern you made by hand (or one changed since you last turned it), the
  knob first jumps to that pattern's own %, then moves from there: a kick on every quarter of one bar
  shows 25, whatever Fill said before. Turned back, it still comes back to where you started.

## 0.3.55

Firmware identity FM-1_889. Fill and Notes turned back come back to where you started.

- Turn Fill or Notes up and then down again, and you are back at exactly the pattern you started
  with: the hits that came go again, the last one first. Turned down and up again, the hits that went
  come back, the same ones. Any way round, at the same knob you hear the same pattern. Something new
  is a new pattern (black 10), as before.

## 0.3.54

Firmware identity FM-1_888. Fill and Notes play the intensity, live; Less is gone. (Built on the Gen line
of 0.3.53.)

- Fill (drums) and Notes (the 303) now change the pattern as you turn them: up, hits come in at once,
  by chance, where the sound likes to play; down, they go, the weakest places first (a kick keeps its
  first step longest). Hits taken away are remembered and likeliest to come back when you turn up
  again, and the 303's rests keep their notes, accents and slides, so a line comes back as it was.
- A pattern that doesn't match the knob, made by hand or after the knob was turned, counts as if it
  did. Four quarters with Fill at 80: turn up and the other twelve steps fill gradually from 81 to
  100; turn down and nothing goes until Fill reaches 25 (four of sixteen), then it follows the knob.
  A pattern busier than the knob is the mirror. A calm pattern never jumps to full because of where
  the knob happened to be.
- Less is gone: a new pattern has exactly Fill's % of its steps (before it was up to Less % fewer).
  The drum tracks' starting Fill is lower to match (kick 13, snare 11, hat 28, perc 11). Fill moved
  to KNOB 2 on the Pattern page (HOME), where the 303's Notes is; KNOB 3 is empty. On the PRESETS
  encoder's list, Less's place is the 303's Notes.
- Bars takes effect at once, and a longer pattern repeats what it had into the new bars (1 bar to 2:
  bar 1 twice; 2 to 4: bars 1-2 twice), drums and the 303 alike. Shorter, the steps past the end wait.
- Notes can no longer be recorded with REC (as Fill), since it now changes the pattern itself.

## 0.3.53

Firmware identity FM-1_887. The first generative sound: a new kind, Gen, with Deviance, chords in the
303's scale, and a ring-out instead of a sudden stop; a low-pass on every track; and the mutes recorded.
(0.3.45 to 0.3.48, ids 879 to 882, a 0.3.49 with id 883, 0.3.50 to 0.3.52 (ids 884 to 886) were test builds of it;
the 0.3.49 below is the banks' release.)

- REC records the mute keys (black 5 to 9) too, like a knob: with REC on and playing, each press goes
  into a lane of that track's mutes, which plays back on the sixteenth it was pressed. REC held and the
  mute key: that lane is erased.
- Low-pass, on every drum track: a soft filter (12 dB an octave, no peak), the Tone page's KNOB 4.
  0 is open, as before; up from there the track grows duller, to about 140 Hz at 100. On a Gen track
  it is the Track FX page's third knob (its filter share has no hits to take) and sits after
  everything, tones and noise. It glides as you turn it and can be recorded with REC.
- Set a drum track's Kind (Tone page, KNOB 1) to Gen and press NEW SOUND (black 11). The track now plays
  a stereo sound made in the background: a chord in the 303's key with a little noise beside it,
  nothing below ~95 Hz, so it leaves the room to the kick and the rumble.
- Every sound is different: its DNA picks a family (saws, squares, organ, vowels, soft, buzz, and now
  and then glass bells), a voicing (a full chord, fifths, a drone in octaves, a ninth chord, the upper
  notes), the register, its filter (smooth or resonant, low or open), vibrato and pulse, and whether
  each step is held (a pad, a drone) or struck (a stab). About a third are dull and dark.
- Its steps are energy, not hits. A step adds energy (a strong one more), time takes it away, and the
  sound never goes silent until a bar has passed without a step. It looks ahead: before a busy part of
  the pattern it grows brighter.
- Its own knobs: Sound page Complex, Movement, Spread, Noise; Tone page Kind, Inertia, Decay and DNA.
  NEW SOUND draws a new DNA. Noise at 100 is 10 % of the sound.
- One Gen track at a time: a second is refused with "ONE GEN TRACK".
- Its Reverb and Delay sends, Level, Mute, Low-pass and Bypass work as on other tracks; the hit effects
  (filter share, drive, modulation) do not reach it yet. The master filter (GLO, Master) does.
- Audio Load's split shows G, the Gen track's share of the time. Projects gain the Gen track's seven values
  and the low-pass (format 21); older ones load as before.
- Deviance is now on the Track page (EDIT, KNOB 1) for every track: drums, Rumble and Gen alike (it
  was the Sound page's KNOB 1, which is now empty). The 303's own Deviance page moved from ENV to EDIT:
  EDIT twice on the 303, and Banks is EDIT's third page there.
- **Chords**, a Gen track's way of moving its chords: the Track page (EDIT), KNOB 2, in Pitch's place.
  - **Stab** (to start): techno stabs. The main chord plays almost all the time; on one or two chosen
    offbeats of the pattern (an offbeat sixteenth most, louder steps and the end of a bar more often,
    never a bar's one) another chord of the scale comes in for a sixteenth, an eighth if the next step
    is empty, and straight back. The places repeat with the pattern like a riff, most times round
    (more with Movement), and now and then on another offbeat. The change takes 5 ms, no click.
  - **Pop**: now and then at the start of a bar another chord of the scale for a bar or two, mostly
    home again, gliding over a quarter (as in the test build 0.3.52). More with Movement.
  - **Dub**: the main chord and the other traded on the played steps by chance, home on each bar's one.
  - **Hold**: one chord (the energy still takes it to its intense side).
  The other chord is mostly the fourth or the fifth, sometimes a third or a sixth away, often with
  another size (a single note up to a ninth).
- SEL, then a black mute key (5 to 9), or a mute key with SEL held: that track is selected, a quick
  jump to it. Nothing is muted, and the bank choice ends.
- Gen's Noise falls off steeply: 100 is as before (10 % of the sound), 50 about 1 %, and the first
  steps up from 0 barely heard (it was half of the top at 25).
- Deviance on a Gen track: Up to
  89 each step moves the sound around its own (its filter, brightness, vibrato, pulse, noise, place in
  the stereo, detune), further the higher you turn it, and never far from where it began. From 90 it
  no longer comes back: each step goes on from where the last one left off, further the nearer 100,
  and once a bar the sound's material wanders too. A new sound (NEW SOUND, DNA) starts from its own
  again. The default is 40.
- Its chords follow the 303's scale (all seven, not just minor and major), and the intense side of a
  sound may move to another chord that fits, mostly the fourth or the fifth. How full a chord is
  differs from sound to sound: sometimes a single note, mostly three or four, now and then a seventh
  or a ninth. Complex lets the intense side grow fuller.
- Mute rings out: Gen fades over a second or two instead of cutting off, and comes back quickly when
  unmuted. Stopping, clearing it, and switching to a bank or kind without Gen let it ring out the same
  way, with the level and sends it had. Panic still stops it at once.

## 0.3.49

Firmware identity FM-1_883. Tracks that stay together, and banks that change in time.

- Tracks of the same length no longer drift apart. Before, turning a track's Bars, a bank change or
  an undo in the middle of a bar could start one track's bar again while the others went on, so a
  1-bar hat could end up some sixteenths off a 1-bar kick until you stopped. Now every track counts
  its place from one shared clock, the 303 too.
- **EDIT twice: the new Banks page.** Its two settings are the same for every bank.
- **Sync** (On to start): when the bank changes, every track falls in line with track 1. Track 1
  goes on exactly where it is, never cut or moved; the others play as if they had started together
  with track 1's current loop. Off: they go on from where they were.
- **Switch** (Now to start, or 1, 4 or 8 bars): a change of bank waits for the 1 of the next round of
  that many bars. The rounds are the phrase's (the 8 bars on the screen, counted from PLAY), not
  counted from your press: with 4 bars, a bank chosen in bar 3 comes in on bar 5, one chosen in bar 6
  on the next bar 1. While it waits SEL blinks, and on the bank keys the bank waiting blinks. Choose
  another bank to change your mind, the bank playing to cancel. Stopping makes it at once, and a
  copy (SEL held) is always at once.
- At a change of bank while playing, what sounds rings out into the new bank instead of being cut.
- **Rnd len** moved to the Rhythm page (HOME twice, KNOB 3) and is now a %: how many of the track's
  new patterns get a length by chance (1 to 8 bars, sometimes a bar short), instead of Bars. 0 % to
  start, so every new pattern plays Bars. Songs saved with a random length (1-N bars) load as 100 %.
- The starting set's Perc track no longer draws a random length (its Rnd len is 0 too).

## 0.3.44

Firmware identity FM-1_878. Room for the generative sounds to come; nothing new to play yet.

- The screen's tall parts (the tracks, the song list, the start screen) are drawn in two strips, top
  and bottom, instead of all at once. They look the same. This frees 34 KB of memory.
- Undo (black 3) keeps seven edits, or two when a track has automation (it kept nine and three).
  Two bank switches can still be undone. This frees 2.8 KB.
- If the screen flickers or tears where it did not before, say so: that is what to look for.

## 0.3.43

Firmware identity FM-1_877. The beat and the strengths on the step keys, and clearing one track.
Brings together the 0.3.40-0.3.42 line and what was made alongside it.

- The quarters' empty steps (white keys 1, 5, 9 and 13; a track in triplets 1, 4, 7 and 10) glow
  faintly, fainter than any hit, so you can see where the beat is. A hit on a quarter shows as a hit.
- A soft drum hit lights dim, a strong one bright, so you can tell them apart on the keys. The 303's
  notes all stay bright. The playhead walks over them as before.
- **GLO + EDIT** asks "CLEAR Kick?" (or whichever track is selected); GLO + EDIT again says yes,
  anything else keeps it. The track empties: no hits or notes, 1 bar, Fixed, every chance on it
  (Evolve, Deviance, Pitch, Dynamics; the 303's Chaos too) at 0 and its other settings, effects
  included, at their defaults. Its automation goes too, and a Kick's Rumble stops.
- Its kind (Kick, Snare...), its sound, its mute and its level stay, and the other tracks play on.
  Undo (black 3) brings it all back.

## 0.3.42

Firmware identity FM-1_876. Rumble stays on the Kick effect pages.

- Removed the separate Rumble row, child selection and scrolling track list.
  SELECT and OCT-/+ select only the five main tracks, even with four Kicks.
- Kick ENV cycles Sound / Tone / Rumble / Texture / Layer / Sound. Non-Kick
  tracks omit the Rumble pages. NEW SOUND on those pages randomises only Rumble;
  elsewhere it changes the instrument. Step keys continue editing the main track.
- Removed child-specific HOME/EDIT/FX/LFO routing. Assignable encoder targets,
  effect settings, format 19 and the 875 DSP remain unchanged.
- Firmware resource checks and host controls/scenario tests cover navigation,
  ENV cycling, normal step editing and isolated Rumble randomisation.

## 0.3.41

Firmware identity FM-1_875. Offbeat Rumble swell without a new attack.

- Each actual Kick starts a tempo-scaled hold and smoothstep rise. The envelope
  reaches full level one eighth after that hit; its final 15% of a quarter-note
  rises with zero endpoint slope. Incoming kicks fade the previous envelope down
  smoothly; the latest hit restarts the timing rather than stacking new attacks.
- During the hidden part, higher feedback retains the excitation, blended by
  Duck amount. Tail controls the decay as it swells into view. No long audio
  delay or extra effect chain is added. Stop/reset cancel the pending rise.
- Duck defaults to 100. NEW SOUND preserves the chosen Duck amount, so random
  timbres do not reintroduce an unwanted attack. Saved settings remain unchanged.
- Host checks cover timing at 60/112/132/200/300 BPM, smooth ramps, retriggers,
  stop cancellation and actual swing-delayed Kick scheduling. Format remains 19.

## 0.3.40

Firmware identity FM-1_874. Per-kick Rumble layers and a wider random sound palette.

- Each Kick has a selectable child row without a sequencer. SELECT visits children;
  OCT-/+ retain main-track navigation. Kick ENV also opens the child panel.
- NEW SOUND on the child randomises it independently of the Kick and its pattern,
  with undo/redo. Nine controls cover level, tail, colour, drive, duck, width,
  movement, internal shape and mute over three ENV pages. Settings save per bank.
- The 873 pitched-oscillator prototype is replaced by real kick audio driving a
  compact two-line scattering tank at quarter sample rate. Each parent has its
  own state. Output interpolation, gain/duck smoothing and four 150 Hz Side HP
  poles run at full rate. Shape replacement fades out before resetting the tank.
- Up to four independent kick layers need no extra FM voices or pool buffers.
  The fixed 17760-byte undo budget stays fixed despite the larger project layout.
- Global FX moved from FX to the first GLO page. New defaults are Reverb 30,
  Delay 50, Filter 100, Drive 100. Assignable encoder targets now include all
  layer controls; existing Rumble assignment positions map to per-track controls.
- Format 19 appends nine parameters per drum track; projects are 1848 bytes and
  paired bank records still fit their sectors. Earlier layouts remain readable.
- Resource-checked firmware, DSP/UBSan, controls/storage and full app scenarios
  pass. No-input silence, seeded variation, Side filtering, four active layers,
  randomisation isolation/undo/save and navigation are covered on host. Actual
  sound quality, device render peaks and dropouts require FM-1 evaluation.

## 0.3.39

Firmware identity FM-1_873. Rumble return and assignable navigation encoders.

- FX's fourth page provides Rumble level (0 off), Tonality, Tail and Movement.
  One kick-excited synthesis return adds a mono bass core, gliding tonal motion
  and quieter stereo partials. Four 150 Hz high-pass poles suppress low Side
  content. No delay buffers, extra FM voices or additional effect chain.
- Actual kick triggers excite and duck the return at their scheduled time.
  Gain, colour, pitch and stop are smoothed. Off and unexcited states bypass
  per-sample synthesis. Audio Load attributes the new return to FX.
- GLO's sixth page, Controls, assigns SELECT and ALGORITHM to any PRESETS target.
  Defaults remain Track/Page; PRESETS keeps Glue. Page buttons remain available.
  Mixer SELECT and preset-list SELECT keep priority over custom assignments.
- Rumble is bank-local and automatable. Assignments are kept across bank changes
  and saved. Format 18 uses twelve reserved bytes for six new globals, preserving
  project/bank sizes. Existing Rumble drum kind remains available separately.
- Host signal/UI tests cover stereo, mono fundamental, smooth edits, buffer
  invariance, stop/panic, remapping, persistence and recovery. Sound quality
  and real-device load require FM-1 evaluation.

## 0.3.38

Firmware identity FM-1_872. The 303's generator and live step editing.

- Notes 0ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“100% sets the exact rounded note count in the playing length, including
  triplets. Musical position and motif weighting choose placement; Chaos loosens it.
- Inactive generated steps also hold pitch, accent and slide. Step keys reveal
  those properties; switching off retains pitch and slide. Grid conversion and
  saving preserve inactive properties. New subdivisions inherit nearby latent
  properties with their gate off; sounding steps win grid collisions.
- Slides and Accents show percentages and support 0% and 100%; intermediate
  values remain musically weighted probabilities. Evolve can change inactive
  properties and toggles gates without rerolling the step.
- Saved format 17 and parameter indices stay unchanged. Existing stored patterns
  are retained; Notes' exact-count rule applies when generating a new pattern.
- Regression coverage includes real step keys, grid changes, persistence, all
  note percentages and lengths, and a fixed overload through the final limiter.

## 0.3.37

Firmware identity FM-1_871. Drum pattern density follows the generated length.

- Fill sets the share of available steps to fill. Less sets how much of that hit count
  can be removed at random. Fill 50% and Less 25% give 6ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“8 hits in one 16-step bar
  and 12ÃƒÂ¢Ã¢â€šÂ¬Ã¢â‚¬Å“16 hits in two bars. Less 0% gives an exact count.
- Triplets and random lengths use the actual number of available steps. Older songs
  and banks keep their patterns and convert their generator settings to percentages.

## 0.3.35

Firmware identity FM-1_869. Rumble without clicks.

- **Rumble:** it clicked whenever something cut it off. A new rumble note cut the one before in
  12 ms, too quick for so low a wave, and a kick ducked it to nothing at once. Now the old note
  fades out over 60 ms under the new one's swell, and a kick ducks it over about 12 ms. It still
  pumps between the beats, only without the clicks.

## 0.3.34

Firmware identity FM-1_868. A new kind of sound: Rumble.

- **Rumble**, the eighth kind for the four drum tracks (Sound page, KNOB 1 Kind, then NEW SOUND):
  a techno rumble, heavy but not muddy. A low sine that swells in rather than strikes, a little FM
  grit, low noise and a low ring under it, through its own drive between a high-pass (no sub smeared
  into the distortion) and a low-pass (no fizz). It is drawn at the kick's pitch when a kick plays
  on another track, and every kick ducks it, so it pumps in between the beats, as a side-chained
  reverb would. Its patterns land between the kicks. Spike drives it harder and opens it up.
- Songs saved before keep their sounds; it costs no more than any other sound.

## 0.3.33

Firmware identity FM-1_867. The song list keeps itself.

- **Only songs on the list:** a song with more than two banks, or with automation, keeps the rest in
  slots of its own, from the top down. Those slots are no longer on the save and load lists (the list
  ends before them), so they can't be picked, saved over or mistaken for free places. A song reads
  "song, 4 slots", and the top of the list says how many slots are free. Saving a song never touches
  another song or its slots.
- **Copy a song:** on the list, SEL on a song, then SEL again on a free slot. The copy takes all its
  banks and automation along.
- **Delete a song:** on the list, HOME on a song, HOME again to say yes. Its extra slots go with it.
- **Erase all songs:** on the list, GLO + HOME, and GLO + HOME again to say yes. What plays now stays
  (clear all, GLO + HOME away from the list, empties that).
- Any other button cancels a copy or a question; the list stays open. A delete cut short by power off
  leaves no lost slots: they count as free again.

## 0.3.32

Firmware identity FM-1_866. Eight live banks, explicit copy, bank-aware undo.

- Tap/release SEL then white 1-8 selects a bank; an empty bank copies the current one.
  Hold SEL with white 1-8 to overwrite and switch, without a confirmation menu or hold timer.
  Tap SEL again to cancel selection. Same-bank copy does nothing. White 16 still makes Chance;
  selecting the current bank exits Chance. Copying Chance captures the audible scene while its
  source keeps the original. Tempo and device-wide settings remain shared.
- Copies include automation. If the shared 28-lane pool cannot fit a complete copy, the operation
  is refused before changing anything (COPY NOT MADE / AUTOMATION FULL).
- A bounded 17,760-byte undo journal replaces the old six-step buffer. It restores navigation,
  overwritten bank contents, empty-bank status, Chance state and automation, with redo. It keeps
  up to 9 ordinary edits without automation, 3 with automation, or 2 full copy operations. Oldest
  operations expire as space is needed; an edit after undo discards redo. Song load and Clear All
  start a new history. No flash writes are added during playback.
- Existing project format and song part IDs stay unchanged. Songs containing banks 9-12 are
  refused on load and save, without changing them. If active startup storage uses those banks,
  it is protected from autosave and manual save; use 0.3.29 to reorganise/save it first. Explicit
  Clear All or loading a compatible song starts an eight-bank workspace. Saved legacy songs remain.
- Together with 0.3.30 (the newer FM-1s) and 0.3.31 (Drive without clicks). A test build of the
  banks alone went out as FM-1_864, the same identity as 0.3.30: update to this one.

## 0.3.31

Firmware identity FM-1_865. Drive without clicks.

- **Drive on the 303:** with any Drive on the acid line (from 1), a clean bass (a sine, say) clicked
  at the start of every note. The drive's DC filter took a little of the note itself, was left where
  it was when the line went quiet, and came back as a step at the next note. Now it follows only
  what the drive adds, and the drive (and the moving filter and the mod effect after it) runs out
  after each note. With a little drive a sine sounds as clean as without it; turned up it still warms.

## 0.3.30

Firmware identity FM-1_864. The newer FM-1s.

- **Newer FM-1s:** units sold since autumn 2026 (mostly through AliExpress) have a UCUN UC25HQ80
  flash in place of the Puya P25Q80H. Wild knew only the Puya: on a newer unit nothing was saved
  ("flash error", everything in RAM) and no update could start. Now both are accepted: saving,
  presets and songs, and updates with M-UPGRADE or FM-1 Switch work on either. Any other chip is
  still left alone, RAM only.
- **Rescue:** the chip's own update mode rescue (FM-1 Switch's tools) accepts the newer flash too.
- Not yet tried on a newer unit: if you have one, tell us whether a save survives a power cycle.

## 0.3.29

Firmware identity FM-1_863. Clear all starts from nothing.

- **Clear all, GLO + HOME:** bank 1 now starts empty: no hits on the drum tracks and no notes on the
  303, every track 1 bar long with Rnd len on Fixed, and nothing left to chance: Loose, Chaos, Motion,
  Mutate and Space at 0, each drum track's Evolve, Deviance, Dynamics and Pitch at 0, the 303's Evolve,
  Chaos and Deviance at 0. Build it up from there with steps or new patterns. Sounds, effects and
  levels start from the defaults as before.
- RESET (HOME, SAVE) is unchanged: the defaults with new patterns.

## 0.3.28

Firmware identity FM-1_862. Songs keep their banks; clear all for a clean start.

- **A preset is a song:** saving one saves all its banks and their automation, and loading it brings
  exactly those banks and starts on bank 1. Another song's banks never come along any more.
- **Room:** a song's own slot holds banks 1 and 2. Each further two banks, and the automation, take
  one more slot, from the top of the list down (064, 063 ...). The list shows those as "in 001", and
  the song's own slot as "used +3". A song with all 12 banks and automation takes 7 slots. If there is
  no room left, the save says so and nothing is saved.
- Presets saved before load as songs of one bank.
- **Clear all, GLO + HOME:** asks "CLEAR ALL?", and GLO + HOME again says yes (SAVE or a key keeps everything).
  Every bank is emptied and all automation erased, and bank 1 starts from the defaults: a clean
  starting point. Your saved songs are not touched.
- **GLO + REC:** erases the selected track's automation in the bank playing, at once.

## 0.3.27

Firmware identity FM-1_861. SEL alone takes you home to bank 1.

- **SEL alone:** back to bank 1 from wherever you are, as you left it (a scene by chance in the bank
  you leave ends there, and that bank keeps how it was before the scene). In bank 1 with a scene by
  chance playing, SEL alone ends the scene.
- **SEL mode is gone** from the Scene page (GLOBAL, page 5): A/B and Copy are what the banks do now,
  and Chance is SEL + white 16. 303 waves is on KNOB 1 of the Scene page now.

## 0.3.26

Firmware identity FM-1_860. Automation: REC records what you do with the knobs.

- **REC, turn, REC:** press REC (it lights, and REC shows red in the header), then turn any knob
  while the sequence plays; from your first touch its value is recorded. Press REC again and your
  moves play back in a loop. Several knobs can be recorded at once, also the mixer's faders.
- **The loop** is as long as you recorded, made 1, 2, 4 or 8 bars, and runs in step with the phrase
  (the bars shown at the bottom). Where you did not touch the knob, it keeps the value it had.
- **Your hand wins:** turn a knob that has automation and it follows you; a second after you let go,
  the automation takes it back. Record it again to replace it.
- **Erase:** hold REC and turn the knob. A red dot over a knob shows it has automation.
- **A new pattern, clean knobs:** a new pattern on a track (black 10, MIDI C1-E1) erases that track's
  automation (its knobs and its mixer fader); on all tracks (GLO + black 10, CC 118) that of every
  track that gets one. The global knobs' automation (master, FX bus, Glue, Groove) stays.
- **Per bank:** each bank has its own automation. 28 recorded knobs in all, shared by the banks; it is
  saved by itself like the banks, once stopped and quiet.
- Knobs that set what the patterns are (Bars, Rnd len, Hits, Kind, Grid) and the device's (tempo,
  MIDI, the Setup and Scene pages) are not recorded. Stopping, or changing bank, ends a recording.

## 0.3.25

Firmware identity FM-1_859. Twelve banks, for sharp turns in a live set.

- **Banks:** hold SEL and press one of the white keys 1-12. Each key is a bank: a whole setup of its
  own, with the patterns of all five tracks, the sounds, the effects and the settings. It comes in at
  once and plays from where the sequence is; the tempo, the level and the Setup and Scene pages stay
  the same for all banks. The bank you leave keeps everything you did in it.
- **An empty bank** starts as a copy of the one playing, so you can build the next part from where
  you are.
- **While SEL is held** the white keys show the banks: lit is the one playing, dim the ones with
  something in them.
- **SEL + key 16 (Chance):** a new scene by chance at every press (which tracks play, how much of each
  effect). Change bank and the bank keeps how it was before the scene.
- SEL on its own works as before, as long as no white key was pressed while it was held.
- The banks are saved by themselves like the project: once stopped and quiet. A preset holds the bank
  that plays when you save it, and loading one replaces the bank playing.
- **Undo is 6 steps now** (was 12) to make room, and it starts afresh in each bank.

## 0.3.24

Firmware identity FM-1_858. A Fixed length is the length.

- **Rnd len at Fixed plays the Bars you set:** a drum track that had drawn a random length (an odd
  one, such as a bar and 13 steps) kept it after Rnd len went back to Fixed, so it drifted against the
  others, and setting Bars to the value it already showed did nothing. Now Fixed takes the track back
  to its Bars at once, and every new pattern on a Fixed track is exactly its Bars long.
- **After loading a project:** a new pattern follows the Bars it was saved with. Before, it could
  keep the pattern's old length, and Bars had to be turned away and back for it to take.

Firmware identity FM-1_857. How much battery is left, on the screen.

- **The battery in the header:** a battery beside the tempo, filled as far as it is, with the % in
  it. Red at 10 % and below. It is read every two seconds (no load on the audio) and smoothed, so it
  settles a little after power-on, and it goes up again only when the battery has really been
  charged, not when it recovers a little as the playing stops.
- The % is an estimate from the battery's voltage (the FM-1 has no fuel gauge): it follows a usual
  Li-ion curve and agrees with where the FM-1's own firmware changes its battery bars.
- **On a computer's USB:** a lightning bolt instead, as the battery is charging. A charger alone is
  not seen, so it shows the % then.
- On the Setup page the audio load keeps its place, so the battery is not shown there.

## 0.3.22

Firmware identity FM-1_856. Everything new at once on GLO, and quicker out of the mixer.

- **GLO + black 10:** new patterns on all tracks (this was REC, which now does nothing).
- **GLO + black 11:** new sounds on all tracks that are not muted.
- **Leaving the mixer and Audio Load:** any button except PLAY, SEL and REC closes them. That press
  only closes them, so the page, the track and everything else stay as they were. PLAY, SEL and REC
  work as usual with the mixer open.

## 0.3.21

Firmware identity FM-1_855. Softer soft drum hits.

- **Soft hits at 50:** a drum step's soft strength (the second press on its key) is velocity 50
  instead of 64, and new patterns' soft hits start from 50 too. They show a shade dimmer than
  before on the screen, so strong and soft are easier to tell apart.
- Projects saved before keep their hits as they were (a soft one there stays at 64).

## 0.3.20

Firmware identity FM-1_854. The 303 on Open303's own voice, with Wild's touches on top.

- **Open303's filter:** the 303's diode ladder as mystran and kunn fitted it to a real one (the
  filter X0X uses), in place of Wild's own model. As on a 303, the sound thins out as the resonance
  goes up.
- **Its diodes bend:** each stage of the filter rounds when driven hard, so squelchy lines sing and
  growl a little more (Wild's, on top of Open303).
- **Open303's saw and VCA**, with Wild's bowed ramp, accents that build up with the resonance, a VCA
  that rounds loud accents and the slow drift kept.
- **Lighter to run:** the 303's render costs about 12 % less than in 0.3.19.

## 0.3.19

Firmware identity FM-1_853. The phaser, flanger, chorus and ring modulator without the grit.

- **No more bitcrusher in the modulation effects:** they keep their loudness matched to the dry
  sound, and that gain used to jump every 16 samples, a 2.8 kHz staircase that crunched like a
  bitcrusher, most on bass and kicks. It now slides smoothly, and follows the level more calmly so
  a low note's own wave no longer shakes it (on a 30 Hz tone the added distortion is 7 dB lower).
- **Flanger and chorus tails stay clean:** their delay lines now hold a small floating-point number
  instead of a fixed one, so a quiet tail keeps as much detail as a loud hit (it used to fall to
  a few bits 40 dB down). Same memory, same headroom.
- The effects sound otherwise the same and cost about the same to run.

## 0.3.18

Firmware identity FM-1_852. The 303 calibrated as Open303 measured a real one.

- **The 303's knobs over the 303's own ranges:** Cutoff from 314 Hz to 2.4 kHz (it was 30 Hz to
  5.8 kHz), Decay from 200 ms to 2 s (it was 80 ms to 2.5 s), the resonance coming in mostly in the
  knob's first half. Saved projects keep their knob positions, so they sound closer to a 303 now.
- **Env Mod follows Open303's measured curve:** the more of it, the further the envelope sweeps and
  the lower the filter rests, more with the cutoff up, and a little even at 0, as on a 303.
- **The 303's slide:** 60 ms, so a slide gets there within the step, octave jumps too.
- **The 303's VCA:** it opens at once (a de-clicker rounds it), decays slowly while the note is held
  and closes in 1 ms, 50 ms after an accent. The filter envelope pushes it up too: a little on every
  note, a lot on an accent, so accents stand out much more than before.
- **The filters around the ladder** as on the 303: a high-pass before it, a 150 Hz high-pass in the
  resonance's feedback (the bass stays), and the all-pass, high-pass and notch after it that give the
  wave its shape.
- **The 303 square:** Open303's, the ramp through a transistor, at half the saw's level.
- Kept from Wild: the diode ladder, the accent sweep that builds up with the resonance, the bowed
  saw, the drift. The 303 costs no more to run.

## 0.3.17

Firmware identity FM-1_851. Calmer Tune and Pitch knobs.

- **Tune and Pitch move a semitone every two detents, however quick the turn:** Tune on the drums
  and the 303, and Pitch on the drums, no longer speed up when turned fast (a quick twist could
  throw Tune from 0 to +24 at once). Playing with them while the pattern runs, the sound now walks
  up or down the notes instead of jumping. The other knobs still speed up on a quick turn.

## 0.3.16

Firmware identity FM-1_850. The drums and the 303 a little lighter to run, the same sound.

- **An operator that is off or has died away is no longer worked out:** a sound with operators at
  level 0 skips them entirely, and in a hit's tail the ones that have decayed below -120 dB stop
  costing time. What you hear is the same (any difference stays below -80 dBFS).
- The drum effects (phaser, flanger, chorus, ring, tremolo) run over a voice's whole block at once,
  and the resonator and the 303's halfband filter skip steps that changed nothing. Bit for bit the
  same sound.

## 0.3.15

Firmware identity FM-1_849. Fewer dropouts when everything plays at once.

- **The sound is rendered a little further ahead:** three blocks (17 ms) instead of two (12 ms). A
  moment when many hits land together and the render takes longer than the time it has is now
  swallowed by the queue instead of heard as a dropout, as long as it plays within its budget on
  average. Knobs, keys and MIDI answer about 6 ms later.
- After such a moment the render catches up (up to two blocks a turn) and wins its lead back.
- Audio Load's PCM ready reads out of 3.

## 0.3.14

Firmware identity FM-1_848. Audio Load shows where the time goes.

- **Audio Load (GLO + OCT+) splits the render:** a new row, Split %, shows the share of the audio
  budget the drum voices (D), the 303 (A), the sequencer with the reverb and delay (F) and the master
  chain with the Glue (M) take, over the last quarter second. The output IRQ's and the screen's peaks
  now share a row.
- RAM free reads right again (it still counted the old 96 KB since 0.3.13).

## 0.3.13

Firmware identity FM-1_847. Lighter to run, the same sound.

- **Lower Audio Load.** The code that makes the sound every sample (the drum voices, the 303, the
  reverb and delay, the Glue and the limiter) and the tables it reads now run from the FM-1's RAM
  instead of from its flash through a cache. Nothing about the sound changes: it is the same code,
  only where it lies.
- **Fewer sums per sample.** The drums' resonator, noise and insert filters, the 303's insert filter
  and the master filter work out their coefficients when their settings change instead of
  dividing every sample; the sine the FM voices are made of is cheaper to look up. The difference in
  the output is rounding only (at most -80 dBFS, about 98 dB under the music). On a computer, a heavy
  patch renders about 17 % faster; on the FM-1 the RAM move should count for more.
- Everything added for sound quality stays: the 303's 2x oversampling, the anti-aliased drive and
  clip, the Glue, all of it.

## 0.3.12

Firmware identity FM-1_846. A more analogue 303.

- **The 303's filter sweeps smoothly.** The cutoff, the resonance and their make-up gain now move
  every sample instead of in steps of eight, so fast Env Mod and accent sweeps are cleaner.
- **The saw bows a little**, as the 303's does (its ramp is a capacitor charging): steeper at the
  bottom, rounder at the top. The square, made from the saw, follows.
- **The VCA rounds loud notes**, as the 303's transistor VCA does: accents with the resonance up get
  a little bite instead of only getting louder.
- **A slow analogue drift:** the pitch wanders a few cents and the cutoff a few per cent, each on a
  slow way of its own.
- About 15 % more time for the 303 voice (around 2 % of the whole render).

## 0.3.11

Firmware identity FM-1_845. A softer soft hit.

- **The soft strength on the drum steps is now 64 instead of 80**, so it stands clearly apart from
  the strong one (100). A second press on a strong step makes it 64; any hit over 82 counts as
  strong. New patterns' soft hits start from 64 too (down to 20 at Dynamics 100).

## 0.3.10

Firmware identity FM-1_844. The 303's steps work like the drums'.

- **A 303 step key now goes accent, plain, off.** Press an empty step: a note on the root with an
  accent. Press it again: the accent comes off (a slide on it stays). Again: the note is gone. So
  it works like the drum steps' strong, soft, off. Holding a step and turning KNOB 1 (note), KNOB 2
  (accent) and KNOB 3 (slide) works as before.

## 0.3.9

Firmware identity FM-1_843. Two strengths on the step keys.

- **A step key now has two strengths.** Press an empty step: a strong hit (velocity 100, as
  before). Press it again: soft (80). Again: off. A hit already there goes one strength down
  whatever its velocity: anything over 90 becomes soft, 90 or under goes off. Holding a step and
  turning KNOB 1 still sets any velocity 1-127, and letting go after a turn changes nothing more.
  The 303's steps work as before (a press on a note takes it off).
- **New drum patterns use the same two strengths** as their first layer: strong on most quarters
  (85 %) and on about half of the other steps (45 %), soft otherwise. **Dynamics** (Rhythm page,
  KNOB 2) now spreads them from there: at 0 every hit is exactly 127 or 80, at 100 a strong one
  goes down to 95 and a soft one to 20.

## 0.3.8

Firmware identity FM-1_842. Drums that play like hands.

- **New drum hits lean strong.** A new pattern's velocities now sit mostly in the upper part of
  MIDI's 1-127: the quarters nearly always hard, but about one in seven a softer one; the steps
  between them spread wider, still mostly strong. Before, they were spread evenly between about
  half and full by where they fell.
- **Dynamics**, a new knob per drum track on the Rhythm page (HOME twice, KNOB 2): how soft the hits
  may get, 0-100, 50 to start. At 0 every hit is full, at 100 down to about 17. It shapes new
  patterns (black 10, REC); the hits already there stay, and a held step's KNOB 1 still sets one
  by hand. Saved with the project; older projects get 50.
- The 303's Deviance reads the drums as calm or hard as before, with the louder hits taken into
  account.

## 0.3.7

Firmware identity FM-1_841. Tracks that stay out of the Drift.

- **Each track can go past Chaos, Motion and Mutate.** A new page, **Routing**, comes after Drift
  (press LFO twice). Its knob **Drift** is the selected track's: **In** (as before, the default) or
  **Bypass**. A track at Bypass goes straight on to the master filter, the Glue and out: the
  glitches (beat repeat, reverse, tape stop) never cut it up, its moving filter stands still where
  it rests, and Mutate leaves its mute alone. Its reverb and delay sends work as before, and Space
  still moves the rooms for everyone. Every track has its own, the 303 too, and a **B** on a
  track's row shows it is out. Keep the kick and the 303 steady while the rest breaks up.
- **Mutade is now called Mutate.** It does the same.
- The master filter (hi cut, lo cut) now comes after the glitches, so a beat repeat is filtered as
  it plays rather than as it was recorded. You will hardly hear it.
- Projects and presets from before load as they were, every track In.

## 0.3.6

Firmware identity FM-1_840. Triplets.

- **Any track can run in triplets.** Press HOME twice for the new **Rhythm** page; its **Grid**
  knob turns the selected track (the 303 too) from 16ths to **Triplets**: eighth-note triplets,
  three steps to a quarter, 12 to a bar. White keys 1-12 are then the bar's steps, in groups of
  three, one group per beat; keys 13-16 do nothing. On the screen the row draws its 12 steps where
  they fall in time against the other tracks, and the length reads e.g. "2b 3". The other tracks
  play on in 16ths, so you can lay a triplet hat or a triplet acid line over a straight beat.
- **Turning Grid keeps the groove.** The pattern moves along with it: every hit goes to the nearest
  step in time (an offbeat eighth becomes the late third triplet, a shuffle), and the track keeps
  its number of bars. Turned back, the triplets land on the first three sixteenths of each beat.
  New patterns in triplets are drawn for triplets: kicks on the beats, hats on the shuffle's late
  third, the 303's rules counting beats of three. Swing leaves triplets alone. Saved with the
  project and the presets; older projects load in 16ths.
- **HOME now has two pages**, Pattern and Rhythm, like the other page buttons. HOME on the Pattern
  page goes on to Rhythm.

## 0.3.5

Firmware identity FM-1_839. A cleaner 303 at the top.

- **The 303 is oversampled.** Its oscillator and diode-ladder filter now run at twice the sample
  rate and come back down through a halfband filter. With the resonance up and the cutoff open
  (or swept open by Env Mod and accents), the filter's clip used to fold overtones back down as a
  faint inharmonic hiss and grit between the notes; that is now about 9 dB lower, and the square
  about 4 dB cleaner. The sound is otherwise the same: the cutoff, the resonance and the level are
  where they were. It costs the acid voice about 70 % more time, about 5 % of the whole render:
  check Audio Load (GLO + OCT+). The drums' FM, the fold and the master bus stay at the normal
  rate: their overtones mostly stay under the top, so oversampling them would cost much and give
  little.

## 0.3.4

Firmware identity FM-1_838. Drums that wander off.

- **Deviance 90 to 100 on a drum track lets the sound itself wander.** Up to 89 nothing changes:
  every hit varies around the sound as before. From 90 the sound moves a little at every sixteenth
  and each hit starts from where the last one left off, never back, so it slowly becomes something
  else: at 90 it has left its kind (a kick no longer a kick) after about 128 bars, at 100 after about
  8. It is as fast however many hits the track plays. The knob's name reads **Wander** from 90.
  Turn it below 90 and the sound stays where it went; save it and it is saved as it is now; a new
  sound (black 11) starts over. A muted track waits. Its loudness keeps a floor (it never wanders
  into silence) and Level, Pan and the crush stay as they are. Not the 303: its Deviance is its own.

## 0.3.3

Firmware identity FM-1_837. The click in the Glue, gone.

- **No more clicks from the Glue.** Its compressor read the level a little wrong (a natural log in
  place of a log2), so as a sound rose or died away its gain jumped about 1.5 dB at a time, in a
  fifth of a millisecond: a click, on almost every hit, louder the higher the Glue and the Glue mix.
  It now follows the level smoothly; it squeezes about the same, a tenth of a dB more at most.
- The Glue's punch (the lift it gives a hit) now comes in over 1.5 ms instead of all at once, which
  ticked too.
- Turning any Glue knob with the Glue over 60 no longer restarts its warmth (a click at each turn).

## 0.3.2

Firmware identity FM-1_836. The 303's Deviance under ENV, and it gets tired.

- **The acid line's Deviance has moved to ENV**, as the drums' Deviance: press ENV three times on
  the acid line for its own page, Deviance on KNOB 1. Its Track page (EDIT) has **Level** back on
  KNOB 4. The drum tracks' ENV still has its two pages.
- **Deviance needs a rest now and then.** Playing hard spends its energy: with hard drums it keeps
  going for about three phrases, give or take, then takes a break of mostly eight bars (now and then
  four or twelve), whatever the drums do: from a bar on a half phrase the knobs go back to their calm
  place in a bar or two, no twists and no build. Then it comes back hard, all at once, from where the
  drums are. With calm drums it doesn't tire and gets its energy back.

## 0.3.1

Firmware identity FM-1_835.

- **Your hand comes first:** turning the acid line's Cutoff, Reso, Env mod or Decay (the Sound page,
  PRESETS or MIDI CC 74 / 71) while Deviance plays takes all four straight to their set values (a
  20 ms glide, so no click). Deviance takes them up again, from there, 2 s after the last turn.

## 0.3.0

Firmware identity FM-1_834. The 303's own Deviance, and a major scale.

- **Deviance for the acid line** (its Track page, KNOB 4, where Level was: Level is on the mixer,
  GLO + OCT-, and PRESETS). It plays Cutoff, Reso, Env mod and Decay as a hand on a 303 would, so
  the acid line keeps moving while you work on the drums, without changing its pattern as Evolve
  does. It follows the drums: the harder they sound (Edge, Drive) and the busier they play, the more
  the resonance goes up, Env Mod to the middle or high and the cutoff to the middle; calm or muted
  drums bring it back. Each knob takes its own time, slow sweeps mostly, now and then a fast one,
  and one move in six goes against the rules. Now and then, on a beat, a quick twist there and back,
  likeliest in bars 4 and 8; in some phrases the cutoff builds over the last four bars and lets go
  on the one. 0 is off (the default); the knobs keep their values and Deviance plays around them.
  Saved with the project (format 13).
- **Major** joins the acid line's scales (Track page, KNOB 3).

## 0.2.1

Firmware identity FM-1_833. A warm Drive.

- **Drive no longer sounds like aliasing.** The grit came from how Drive kept its volume level: it
  reset its gain in steps every 8 samples, which rang as a whine and fizz between the notes'
  harmonics. The gain now glides, and the curve is a cubic (only the 2nd and 3rd harmonics until it
  flattens) worked out between the samples (ADAA), so what it makes over the top no longer folds
  back. At the same settings Drive is a touch gentler than before. Every Drive gets it: the acid
  line's, the drum sounds', and the Glue's warmth over 60.
- **The 303's square is cleaner:** the saw's clip that makes it is anti-aliased too, about 11 dB less
  fizz with the filter open.
- Turning the acid line's Drive no longer clicks.

## 0.2.0

Firmware identity FM-1_832. The 303's diode ladder.

- **The acid line's filter is now the 303's diode ladder:** four stages that load each other, the
  bottom one twice as fast, as with the 303's half-size capacitor. Gentle under the cutoff, about
  18 dB/oct above a resonant peak, and the level stays even as the resonance goes up. It takes
  about 20 % more time for the acid voice: watch Audio Load (GLO + OCT+) on the FM-1.
- **303 waves** (GLOBAL, the Scene page, KNOB 2): **Original** (the default) draws a new acid sound
  with the 303's own waves only, saw or square. **All** draws from all six, as before. Wave on the
  Tone page can still be set to any of them. Kept through SEL, saved with the project (format 12);
  older projects load with Original.

## 0.1.4

Firmware identity FM-1_831. Five-channel mixer.

- GLO + OCT- toggles five faders with signal meters and peak hold.
- SELECT controls channel 1; KNOB1..4 control channels 2..5 (303).
- Encoder decoding keeps full-cycle resolution at slow and fast speeds;
  contact pauses no longer teach false detents that doubled subsequent clicks.
- Levels use existing saved track volumes, clamped to 0..100.
- Audio Load moves to GLO + OCT+; mixer redraw capped at 15 Hz.

## 0.1.3

Firmware identity FM-1_830.

- The tempo stays the same when you switch patterns with SEL A/B or Copy.
- Quarter-note ticks mark steps 1, 5, 9 and 13, rests included.

## 0.1.2

Firmware identity FM-1_829. Audio priority and diagnostics.

- Keep all instruments, effects, mastering and controls.
- Render PCM in a dedicated software interrupt below DMA playback and input
  scanning, above foreground display work. Render at most one half per wake.
- Screen refresh is capped at 30 Hz; input stays responsive between frames.
- GLO + OCT- toggles Audio Load: render current/average/peak, output and screen
  timing peaks, queued PCM, underruns, late output and static free RAM/pool.
- Diagnostics refresh at 4 Hz. CPU values describe render budget, not total CPU.
- Protect snapshots against concurrent rendering; retain startup vector guard fix.
- Physical timing and software interrupt operation require an FM-1 retest.

## 0.1.1

Firmware identity FM-1_828. Startup fix.

- Register the audio interrupt before locking the vector memory region.
- Fix the startup crash observed on hardware at PC 02007B18 in 0.1.0.
- Hardware confirmation of this correction is still required.

## 0.1.0

Firmware identity FM-1_827. Wild (experimental).

- Fork n001se 1.7.1 (b3a4ac2). Continuous PCM lookahead, foreground synthesis, bounded interrupt playback.
- Preserve controls, MIDI, Chaos, acid slides, accents and effects.
- Two 256-frame blocks at 44.1 kHz; underrun fade and recovery, render timing counters.
- Hardware timing and resource margin remain unverified until an FM-1 run.

## 1.7.1

Firmware identity FM-1_825.

- **The acid line is closer to a real TB-303.**
  - **Slides** take 60 ms, as on a 303 (45 before), so they are a little slower and a big slide at a
    fast tempo stops further short of its note.
  - **An accent on a slid note** no longer starts a new accent: as on a 303 it takes the filter
    envelope where it has decayed to, so it is a weak one. Accents on notes of their own are as before.
  - **Env Mod lowers where the sweep starts**, as on a 303: up to 1.5 octaves under the Cutoff at
    100. The top of the sweep stays where it was.
  - **The attack:** a plain note fades in softly (3 ms), an accent hits at once, which gives the
    accent its click.
  - **The square** is now made from the saw the way the 303 does it: rounded on the way up, with a
    slant on top, instead of a clean square.

  Saved projects load as before; they just sound more like a 303.

## 1.7.0

Firmware identity FM-1_824.

- **Glue is now a light mastering chain**, in the spirit of a one-knob mastering plugin. Its
  amount stays on the Master page (knob 4); how it sounds is on a new **Glue page** (GLOBAL's second,
  so Groove, Setup and Scene move one page on):
  - **Glue mix:** parallel compression, how much of the compressed mix against what goes in. 50 by
    default: tight, but the hits keep their punch. A gentle transient expander in the compressor lets
    the hits through.
  - **Glue EQ:** an EQ that listens. It follows the balance between lows and highs and leans the mix
    towards a pink slope of ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã¢â‚¬Â¹ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬ÃƒÂ¢Ã¢â‚¬Å¾Ã‚Â¢4.5 dB an octave, adds a little foundation and air, takes a little box
    away, and turns the harsh 2ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã¢â‚¬Å“9 kHz down while it stands out. 50 by default, 0 flat.
  - **Color:** an inflator, denser and fuller near the top. 50 by default.
  - **Width:** 0 mono, 50 as it is, 100 twice as wide; the lows under 120 Hz always in mono. 60 by
    default.
- As before, the Glue is loudness matched (the volume is Level's), and 0 turns all of it off. With
  the Glue on, the limiter's ceiling is ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã¢â‚¬Â¹ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬ÃƒÂ¢Ã¢â‚¬Å¾Ã‚Â¢1 dBFS (ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã¢â‚¬Â¹ÃƒÂ¢Ã¢â€šÂ¬Ã‚Â ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬ÃƒÂ¢Ã¢â‚¬Å¾Ã‚Â¢0.3 dBFS off).
- Project format 11: a saved project or preset gets the Glue page's defaults, so one with Glue up
  sounds a little different (more finished) than before. Glue mix 100, Glue EQ 0, Color 0 and Width
  50 come close to the old Glue.

## 1.6.1

Firmware identity FM-1_823.

- **Space moves the delay like an analog delay.** Instead of fading from one length to the next,
  the delay time glides there, so the repeats bend in pitch on the way: up when it gets shorter,
  down when it gets longer, smoothly at both ends. A 1-bar glide between a quarter and a sixteenth
  bends the most (about five semitones at its fastest), a 4-bar glide only a little.

## 1.6.0

Firmware identity FM-1_822.

- **Space (Drift page, knob 4).** The reverb and the delay wander between places of their own: the
  reverb from a small room through the usual one to a big hall (length and tone), the delay between
  a dotted eighth (as before), an eighth, a sixteenth and a quarter. At 0 they stay put as before;
  the higher, the more often they move, but always slowly: each glide takes 1ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã¢â‚¬Å“4 bars and each place
  is held at least 4 bars (about 8 on average at 100). The delay fades from one length to the next,
  so nothing bends in pitch. With Space up, SEL also moves them by the same chance (always at 100).
  Chaos and Motion no longer move the delay time or the reverb's length and tone; Space does.
  Project format 10 (a saved project gets Space 0).

## 1.5.0

Firmware identity FM-1_821.

- **A new kind of sound: Clap.** Three or four quick bursts of band-passed noise, 6ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã¢â‚¬Å“13 ms apart,
  then the tail, with a short FM knock under it and now and then the resonator as a room. The
  bursts are drawn anew on every hit, so no two claps are the same. Choose it with Kind on the Tone
  page and draw a new sound (black 11). Its patterns lean on beats 2 and 4, like a snare's, with a
  few pushes around them.

## 1.4.1

Firmware identity FM-1_820.

- **More octaves in the acid line, the 303 way.** Notes side by side are pushed apart: next to a
  low note the next one goes up an octave, and after one up the next comes back down (now and then
  below the root). The same Octaves setting gives about 40 % of neighbouring notes an octave apart
  where 1.4.0 gave about 25 %; at 35 % and up most of the line jumps. Octaves starts at 30 % in a
  new project (a saved project keeps its value). Chaos loosens the rule as it loosens the others.
- **Beat repeat, shorter and with the swing.** A repeat lasts an eighth at most, and an eighth goes
  by before the next glitch, so a fill becomes a repeat, a pause, a repeat. With swing its sixteenths
  and thirty-seconds come on the swung grid (long, short), so the repeat keeps the groove. In bars 4
  and 8 the eighths of the third quarter can bring a glitch too.

## 1.4.0

Firmware identity FM-1_819.

The acid line is rebuilt after the TB-303, its sequencer and its sound.

- **A musical generator.** A new pattern starts from the rhythm: notes likelier on the one, the
  beats and the offbeat eighths, with rests between. It is a motif, a bar or half a bar twice, that
  repeats over the bars with small variations, most at the end of bars 2 and 4. Then the notes: the
  root and the fifth most, then the third and the seventh, mostly small steps or repeats with a leap
  now and then, and now and then a note outside the scale. Then the octaves (up likelier off the
  beat), accents where they push the rhythm (off the beat, after a rest), and slides where they move
  the line: most into a different note, and most of all into an octave jump.
- **Chaos for the acid line** (Tone page, KNOB 4, 0ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã¢â‚¬Å“100 %, 25 % to start with). At 0 % the line
  follows the rules above; at 100 % the scale, the beat and the motif are gone: any note, wild
  octaves (up to two), accents and slides anywhere. In between, every chance moves step by step.
- **The 303's gate and slide.** A note's gate is half a step. A slide holds the gate into the next
  step, which glides to its note with no new attack: the VCA and the filter envelope go on as they
  are. A note that is not slid into is a new attack; a rest closes the gate; a slide into a rest
  makes a longer note. Slides in a row make one long movement, also from the last step into the
  first. The oscillator runs on and is never reset.
- **The 303's slide.** The pitch glides through an RC (45 ms), at the same speed whatever the
  interval, so a big slide may not get there before the next note, which then slides on from where
  the pitch is.
- **The 303's filter.** A model of its diode ladder (one stage an octave lower than the other
  three, about 18 dB/oct in the octave above the cutoff) with the 303's high-pass in the resonance
  feedback, so the bass stays when the resonance goes up. It saturates where it resonates and stays
  stable at full resonance. Its level is matched across the resonance.
- **Accent** raises the VCA and the cutoff through a sweep capacitor: accents in a row build up,
  the more the higher the resonance. An accent on a slid note works without a new attack.
- Projects and presets from before keep everything; the acid line's Chaos starts at 25 %.

## 1.3.1

Firmware identity FM-1_818.

- **SEL mode Chance:** while the scene by chance plays, the mute keys (black 5-9) set the original's
  mutes, not the scene's: choose what plays when SEL brings the original back. Their lights show the
  original's mutes meanwhile.

## 1.3.0

Firmware identity FM-1_817.

- **SEL has three modes**, chosen on the new Scene page (GLOBAL, page 4): **Chance** (as before, a
  scene by chance), **A/B** (the first SEL copies everything, patterns, sounds, effects and settings,
  and each SEL after swaps between the two, so two scenes can be worked up and switched between) and
  **Copy** (SEL plays on in a copy; SEL again goes back to the original and the copy's changes are
  gone). The Setup and Scene pages are never swapped.
- **GLOBAL opens on the Master page** (hi cut, lo cut, resonance, Glue), then Groove, Setup, Scene.

## 1.2.0

Firmware identity FM-1_816.

- **SEL: a scene by chance.** SEL draws which tracks play (at least two) and each sound's effects:
  reverb and delay sends, filter share, drive and modulation effect. SEL is lit while the scene
  plays; SEL again puts everything back as it was before, whatever was turned in the scene. Loading a
  preset or a reset ends the scene where it is.
- **Mutade** (Drift page, knob 3): in bars 4 and 8 of the phrase, a quarter at a time, a different
  set of tracks plays by chance (muted ones may come in, playing ones drop out), most often in the
  last quarter. It always goes back to the mutes as set. 0 = off, the default.

## 1.1.0

Firmware identity FM-1_815.

- **A modulation effect per sound** (FX, page 2: Mod): phaser, flanger, chorus, ring modulator or
  tremolo, for each drum track and the acid line, with Amount, Rate and Chance (the share of hits, or
  notes, that get it, drawn per hit). Its sweep runs on between hits, and its loudness is matched to
  what goes in. Projects and presets from 1.0.0 load with it off.
- **Chaos has rules now.** In bars 4 and 8 of the phrase glitches come on the beat, mostly in the last
  quarter, and never run past the bar's end. Elsewhere they come only on an eighth off the beat, an
  eighth long.
- **Tape stop**, a new glitch: the mix slows down to a stop and comes back. Beat repeat can now also
  repeat a 32nd at the end of a fill.
- The texts here, the manual included, are in English.

## 1.0.0

The first public version, tested on the FM-1 (firmware identity FM-1_814: install it with M-UPGRADE).

- **Five tracks:** four FM percussion sounds (kick, snare, hat, perc, click, metal), every hit a
  little different, and **an acid line** in the manner of a TB-303 (saw, square, pulse, tri, sine,
  duo; a resonant ladder filter, accent, slide) with its own random sequencer.
- **Effects per track:** reverb and delay sends that move by chance per hit up to the level set, a
  moving filter, and a warm, loudness-compensated drive. **Chaos** brings glitches: beat repeat and
  reverse.
- **Master page:** hi cut, lo cut, resonance and **Glue**, a loudness-matched bus compressor with a
  limiter at -0.3 dBFS after it.
- **Live:** mutes for all five tracks on black keys 5-9, **undo / redo** on black 3 / 4 (12 deep),
  64 presets (SAVE to save, ARP to load; Program Change loads), a PRESETS encoder that turns any
  parameter (Glue by default).
- **Screen:** the beat counts big over the tracks in the phrase's fourth and eighth bars; a knob
  turned shows its name and value big; the selected track's row stands out.
- **USB:** MIDI and a class-compliant audio input ("n001se FM-1"), switchable in Setup to save CPU.
- The full manual: [docs/MANUAL.txt](docs/MANUAL.txt).

## 0.1.0

- **n001se, the first build.** Four FM percussion sounds (kick, snare, hat, perc to start; click and
  metal too) where every hit varies a little, a random pattern sequencer over them with 1ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã¢â‚¬Å“8 bars a
  track, and drifting effects (filter, drive, delay, reverb) that pick which hits they touch.
- **The keys are the sequencer:** the white keys are the 16 steps of a bar, lit where there is a hit,
  with the playhead walking over them; black keys 1ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã¢â‚¬Å“8 choose the bar; 9ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡Ãƒâ€šÃ‚Â¬ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€¦Ã¢â‚¬Å“11 mute, new pattern, new sound.
- **The phrase:** eight bars across the screen, the eighth red, counting 1 2 3 4 to the next round.
- MIDI in (USB and TRS): notes for new patterns, controllers for the macros and effects, MIDI clock.

## Earlier: FiMba-1

The versions below are FiMba-1's, the kalimba firmware n001se was built from.

## 0.6.1

- **Less work with Reverb at 0:** once the reverb's tail has died away, the reverb stops running until
  you turn it up again (on the FM-1, about 24% ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚Â ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬ÃƒÂ¢Ã¢â‚¬Å¾Ã‚Â¢ 15% CPU when nothing is playing). Nothing changes in
  the sound.

## 0.6.0

- **Reset to the defaults:** hold SAVE for 1.5 s, then press SAVE again to confirm (anything else, or
  waiting 5 s, keeps everything). Every sound setting goes back to its default; the Setup page (Tune,
  MIDI, Theme) stays as it is.
- **MIDI out is off by default.** Turn it on on the Setup page (GLO, KNOB 3). Settings you've already
  saved keep what they had.
- **Wah needs a sound hole:** on the Board and None bodies, Wah and Wah rate are greyed out and don't
  turn ("NO HOLE: BOX OR GOURD").
- **The middle of the kalimba glows:** the key under the lowest tine (white key 9 in Tine, 8 in
  Mirror; in Keyboard, the key that plays middle C) is dimly lit, and lights fully while it rings.

## 0.5.2

- **Wah is how much wah.** With Wah rate on, the hand now flutters from open to the Wah setting and
  back, so Wah 100 is the full sweep and low settings a gentle one. In 0.5.1 it was the other way
  round: the flutter filled what Wah left open, so Wah 1 swept the whole way and Wah 100 didn't move.
- The fastest Wah rates (up to ~8 Hz) now sweep fully instead of being smoothed away.

## 0.5.1

- **The wah is now heard.** Covering the sound hole (ENV ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚Â ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬ÃƒÂ¢Ã¢â‚¬Å¾Ã‚Â¢ Body: Wah, the mod wheel, pressure, the Hole
  key, or Wah rate) muffles the sound like a vowel closing: bright with the hole open, dark and a little
  quieter covered, with a vowel-like peak sweeping through the tines on the way. Before, it only moved a
  resonance below the lowest tine, and barely changed the sound. Box and Gourd have a hole; Board and
  None don't.
- The hand glides over the hole in about 20 ms, so the Hole key covers and uncovers it without a click.
- **Wah rate**'s lowest setting reads **Off** (it was "Hand"): the hole moves only when you move it.

## 0.5.0

- **Theme**, a new knob on the Setup page (GLO, KNOB 4): **Light**, the pale wood and dark ink as
  before, or **Dark**, near-black with cream and amber. In Dark the knob bars and the chips turn cream
  and brown, so amber only means a tine sounding or a knob touched. The tines keep their metal in both.
  The screen changes at once, and the theme is saved with your settings.
- The Setup page's header shows the firmware's version, beside the CPU load.
- Saved settings carry over; Theme starts on Light.

## 0.4.1

- **Tine is now left-first**, as on a 17-key kalimba in C. C4 sits on white key 9, the next note up
  (D4) is on its left, and the scale alternates outward: D6 on the far left, C6 on the far right
  ([#1](https://github.com/jadamsowers/fm1-fimba/issues/1)).
- **Mirror**, a new Layout value (Keys page, KNOB 1), keeps the old right-first arrangement: C4 on
  key 8, D4 on its right.
- Saved settings carry over. A project saved on Tine plays the new way; pick Mirror for the old one.

## 0.4.0

- **16 voices** (up from 12): fewer tines cut short when long-ringing steel tines and patterns overlap.
  Upper overtones that have died away are skipped, so ordinary playing costs less.
- **Worn**: an old, played-in kalimba. Each tine gets its own quirks: a little out of tune (up to ÃƒÆ’Ã†â€™ÃƒÂ¢Ã¢â€šÂ¬Ã…Â¡ÃƒÆ’Ã¢â‚¬Å¡Ãƒâ€šÃ‚Â±12
  cents), a longer or shorter sustain, a faster or slower beat, uneven brightness and level.
- **Pages by button**: each page button owns its pages; press it again for the next (dots in the
  header show which). HOME: Tine ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚Â ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬ÃƒÂ¢Ã¢â‚¬Å¾Ã‚Â¢ **Character** (Worn, Glide, Tuning, Release). ENV: Body.
  FX: Space ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚Â ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬ÃƒÂ¢Ã¢â‚¬Å¾Ã‚Â¢ Color. LFO: Grain ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚Â ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬ÃƒÂ¢Ã¢â‚¬Å¾Ã‚Â¢ Spread. SEL: Keys ÃƒÆ’Ã†â€™Ãƒâ€šÃ‚Â¢ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬Ãƒâ€šÃ‚Â ÃƒÆ’Ã‚Â¢ÃƒÂ¢Ã¢â‚¬Å¡Ã‚Â¬ÃƒÂ¢Ã¢â‚¬Å¾Ã‚Â¢ Play. SEQ: Pattern. GLO: Setup.
- **ARP**: tap to start or stop the pattern; **hold** to open its settings.
- Settings saved by earlier versions carry over; new settings start at their defaults.

## 0.3.0

- The web page installs FiMba-1 on the FM-1 over USB, and offers the highest release.
- It runs on the FM-1: the first install on real hardware boots and plays.

## 0.2.0

- CI builds the firmware package and checks it against FoMni's; a version tag makes a release.

## 0.1.0

- The first release.
