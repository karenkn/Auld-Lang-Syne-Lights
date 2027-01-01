/*
  Auld Lang Syne light show for Jewelbots
  Board: Solo Coding Mode

  HOW TO USE
  Press play on the music and tap the button at the same moment.
  You get three dim white "count-in" blinks, then the melody starts.
  Tap again to stop. The next tap starts from the beginning.

  Lights early or late? Change SYNC_MS below.
*/

// Bigger number = lights happen EARLIER. Smaller (or negative) = LATER.
// 50 makes up for the short delay in the button itself.
const int SYNC_MS = 50;

LED led;
Timer timer;

volatile bool running = false;   // is the show playing?
uint32_t startTicks = 0;         // clock reading when the show started

// ---------- The melody ----------
// Each note has its own color, from low (red) to high (magenta)
enum Pitch { LOW_C, LOW_D, NOTE_F, NOTE_G, NOTE_A, HIGH_C, HIGH_D };

const uint8_t noteColors[7][3] = {   // red, green, blue: each 0 to 63
  {63,  0,  0},   // LOW_C   red
  {63, 16,  0},   // LOW_D   orange
  {63, 40,  0},   // NOTE_F  yellow
  { 0, 63,  0},   // NOTE_G  green
  { 0, 50, 50},   // NOTE_A  cyan=
  { 0,  0, 63},   // HIGH_C  blue
  {63,  0, 50}    // HIGH_D  magenta
};

struct Note {
  uint8_t pitch;
  uint8_t length;   // in half-beats: 1 = short, 2 = one beat, 6 = long
};

// "Should auld acquaintance be forgot..."
const Note verse[] = {
  {LOW_C, 2}, {NOTE_F, 3}, {NOTE_F, 1}, {NOTE_F, 2}, {NOTE_A, 2}, {NOTE_G, 3}, {NOTE_F, 1}, {NOTE_G, 2},
  {NOTE_A, 2}, {NOTE_F, 3}, {NOTE_F, 1}, {NOTE_A, 2}, {HIGH_C, 2}, {HIGH_D, 6},
  {HIGH_D, 2}, {HIGH_C, 3}, {NOTE_A, 1}, {NOTE_A, 2}, {NOTE_F, 2}, {NOTE_G, 3}, {NOTE_F, 1}, {NOTE_G, 2},
  {NOTE_A, 2}, {NOTE_F, 3}, {LOW_D, 1}, {LOW_D, 2}, {LOW_C, 2}, {NOTE_F, 6}
};

// "For auld lang syne..."
const Note chorus[] = {
  {HIGH_D, 2}, {HIGH_C, 3}, {NOTE_A, 1}, {NOTE_A, 2}, {NOTE_F, 2}, {NOTE_G, 3}, {NOTE_F, 1}, {NOTE_G, 2},
  {HIGH_D, 2}, {HIGH_C, 3}, {NOTE_A, 1}, {NOTE_A, 2}, {HIGH_C, 2}, {HIGH_D, 6},
  {HIGH_D, 2}, {HIGH_C, 3}, {NOTE_A, 1}, {NOTE_A, 2}, {NOTE_F, 2}, {NOTE_G, 3}, {NOTE_F, 1}, {NOTE_G, 2},
  {NOTE_A, 2}, {NOTE_F, 3}, {LOW_D, 1}, {LOW_D, 2}, {LOW_C, 2}, {NOTE_F, 6}
};

const int VERSE_NOTES  = sizeof(verse)  / sizeof(verse[0]);
const int CHORUS_NOTES = sizeof(chorus) / sizeof(chorus[0]);

// ---------- The button ----------
void button_press() {            // tapped while unplugged
  running = !running;
}

void charging_button_press() {   // tapped while plugged in
  running = !running;
}

// ---------- Timing ----------
// Milliseconds since the show started
int32_t showTime() {
  uint32_t now;
  uint32_t ticks;
  app_timer_cnt_get(&now);
  app_timer_cnt_diff_compute(now, startTicks, &ticks);
  return (int32_t)((ticks * 125) / 4096) + SYNC_MS;   // 32768 ticks = 1 second
}

// When does this half-beat happen, in milliseconds?
// Steady at 110 beats per minute, then the music slows down at the end.
int32_t beatTime(int32_t halfBeat) {
  if (halfBeat <= 248) return halfBeat * 3000 / 11;
  if (halfBeat <= 252) return 67636 + (halfBeat - 248) * 297;
  if (halfBeat <= 256) return 68825 + (halfBeat - 252) * 333;
  return 70158 + (halfBeat - 256) * 395;
}

// ---------- The lights ----------
// Light one LED in a note's color. brightness: 0 (off) to 63 (full)
// Going around the bracelet: 0 = SW, 1 = NW, 2 = NE, 3 = SE
void glow(int position, int pitch, int brightness) {
  led.setLight(position,
               noteColors[pitch][0] * brightness / 63,
               noteColors[pitch][1] * brightness / 63,
               noteColors[pitch][2] * brightness / 63);
}

// Draw one moment of a note, in the style of the current section
void drawNote(int section, int count, int pitch, int brightness) {
  for (int position = 0; position < 4; position++) {
    int level = 0;

    if (section == 0) {                      // verse 1: one light walks around
      if (position == count % 4) level = brightness;

    } else if (section == 1) {               // chorus 1: opposite pairs
      if (position % 2 == count % 2) level = brightness;

    } else if (section == 2) {               // verse 2: a light with a dim tail
      if (position == count % 4) level = brightness;
      if (position == (count + 3) % 4) level = brightness / 4;

    } else {                                 // chorus 2: all four together
      level = brightness;
    }

    glow(position, pitch, level);
  }
}

// Last long note: a rainbow spins around the bracelet and fades away
void drawFinale(int32_t elapsed, int brightness) {
  for (int position = 0; position < 4; position++) {
    int color = (elapsed / 150 + position * 2) % 7;
    glow(position, color, brightness);
  }
}

// Three dim white blinks before the melody begins
void countIn() {
  for (int beat = 0; beat < 3; beat++) {
    while (running && showTime() < beatTime(beat * 2)) timer.pause(5);
    if (!running) return;
    for (int p = 0; p < 4; p++) led.setLight(p, 8, 8, 8);
    while (running && showTime() < beatTime(beat * 2) + 120) timer.pause(5);
    led.turn_off_all();
  }
}

// Play the verse or chorus, starting at the given half-beat
void playSection(int section, const Note notes[], int howMany, int32_t halfBeat) {
  for (int i = 0; i < howMany; i++) {
    bool lastNote = (section == 3 && i == howMany - 1);
    int32_t noteStart = beatTime(halfBeat);
    int32_t noteEnd = beatTime(halfBeat + notes[i].length);
    if (lastNote) noteEnd = noteStart + 3138;   // the final note is held

    while (running && showTime() < noteStart) timer.pause(5);

    // Start bright and fade out, like a piano string
    while (running) {
      int32_t elapsed = showTime() - noteStart;
      int32_t total = noteEnd - noteStart;
      if (elapsed >= total) break;
      int brightness = 63 - (63 * elapsed / total);
      if (lastNote) drawFinale(elapsed, brightness);
      else drawNote(section, i, notes[i].pitch, brightness);
      timer.pause(10);
    }

    if (!running) return;            // the button was tapped: stop now
    halfBeat += notes[i].length;
  }
}

// ---------- Main program ----------
void setup() {
  set_run_loop_charging();           // keep running while plugged in
}

void loop() {
  if (running) {
    app_timer_cnt_get(&startTicks);  // start the clock
    led.turn_off_all();

    countIn();
    if (running) playSection(0, verse,  VERSE_NOTES,  6);
    if (running) playSection(1, chorus, CHORUS_NOTES, 70);
    if (running) playSection(2, verse,  VERSE_NOTES,  134);
    if (running) playSection(3, chorus, CHORUS_NOTES, 198);

    led.turn_off_all();
    running = false;                 // finished: wait for the next tap
  }
}
