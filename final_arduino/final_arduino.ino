//MIDI stuff
//I created most of these comments at the end of the project, so very sorry that they are kind of bad. I am trying to get better about organizing my code. Hopefully with my report you can still understand it!

#include <MIDI.h>

struct MySettings : public midi::DefaultSettings
{
  static const long BaudRate = 115200;
};

MIDI_CREATE_CUSTOM_INSTANCE(HardwareSerial, Serial, MIDI, MySettings);

const int channel = 1;

int chordVelocity = 127;
int strumVelocity = 127;

// Potentiometers
const int chordPot = A0;
const int strumPot = A1;

// Chord buttons (2 shift registers daisy-chained)
const int buttondata  = 2;
const int buttonclock = 3;
const int buttonlatch = 4;

// Strum pad (1 shift register)
const int strumdata  = 8;
const int strumlatch = 10;
const int strumclock = 9;

// Position of buttons
const uint8_t notes[7] = {0, 1, 2, 3, 4, 5, 6};   // C D E F G A B
const uint8_t minorchord = 9;
const uint8_t sevenchord = 8;
const uint8_t sharpchord = 7;
const uint8_t augchord   = 10;
const uint8_t domchord   = 11;

// # of Semitones above C for diff notes
const uint8_t semi[7] = {0, 2, 4, 5, 7, 9, 11}; //C D E F G A B

//MIDI value for C4, which provides the base for literally every other note
const int C4 = 60;

int one = -1, three = -1, five = -1, seven = -1;

int played[4] = {-1, -1, -1, -1};                          // base chord notes, one-three-five-seven, initialized all as -1
int sounding[8] = {-1, -1, -1, -1, -1, -1, -1, -1};        // note each strum string is playing
bool lastStrum[8] = {false, false, false, false, false, false, false, false}; //sets up last strum memory

//pretty simple shift register code, with 16 bits for buttons
void readButtons(bool bits[16]) {
  digitalWrite(buttonlatch, HIGH);
  delayMicroseconds(20);
  digitalWrite(buttonlatch, LOW);
  for (int i = 0; i < 16; i++) {
    bits[i] = digitalRead(buttondata);
    digitalWrite(buttonclock, HIGH);
    delayMicroseconds(5);
    digitalWrite(buttonclock, LOW);
  }
}

//same as above, but with 8 bits for strumpad
void readStrum(bool strum[8]) {
  digitalWrite(strumlatch, HIGH);
  delayMicroseconds(20);
  digitalWrite(strumlatch, LOW);
  for (int i = 0; i < 8; i++) {
    strum[i] = !digitalRead(strumdata);   // inverted: 0 means strummed because idk the phototransistors r weird
    digitalWrite(strumclock, HIGH);
    delayMicroseconds(5);
    digitalWrite(strumclock, LOW);
  }
}

void updateChord(const bool bits[16]) {
  int note = -1;
  for (int i = 0; i < 7; i++) {
    if (bits[notes[i]]) {
      note = i; //if a chord button reads as true, break (lowest one wins)
      break;
    }
  }
  if (note < 0) {
    one = three = five = seven = -1;
    return;
  }

  //booleans for type-buttons (second section)
  bool minor = bits[minorchord];
  bool sevenBtn = bits[sevenchord];
  bool sharp = bits[sharpchord];
  bool aug   = bits[augchord];
  bool dom   = bits[domchord];

  one   = C4 + semi[note] + (sharp ? 1 : 0); // if a button after the first bit is pressed (above C4), add semitones based on the semi array declared earlier; if sharp, go up another semitone (otherwise add 0)
  //semitone jumps b/n one-three-five change depending on which type-button is pressed
  three = one + (minor ? 3 : 4);
  five  = one + (aug ? 8 : 7);

  if (sevenBtn || dom) { //only add the sevens for the seven chord and dominant
    seven = one + ((minor || dom) ? 10 : 11);
  } else {
    seven = -1;
  }
}

void playChord() {
  int now[4] = {one, three, five, seven}; //put notes into array

  //see if chord has changed
  bool changed = false;
  for (int i = 0; i < 4; i++) {
    if (now[i] != played[i]) changed = true;
  }
  if (!changed) return;

  //if it's changed, send to MIDI!
  for (int i = 0; i < 4; i++) {
    if (played[i] >= 0) MIDI.sendNoteOff(played[i], 0, channel);
  }
  for (int i = 0; i < 4; i++) {
    if (now[i] >= 0) MIDI.sendNoteOn(now[i], chordVelocity, channel);
    played[i] = now[i];
  }
}

void handleStrum(const bool strum[8]) {
  // The 4 chord tones; if there's no seventh, use the root an octave up
  int tones[4] = {one, three, five, (seven >= 0 ? seven : one + 12)};

  for (int i = 0; i < 8; i++) {
    if (strum[i] && !lastStrum[i]) {
      // just strummed: play this string's note +1 octave
      if (one >= 0) {
        int n = tones[i % 4] + 12 + 12 * (i / 4);   // strings 0-3 = +1 octave; 4-7 = +2 octaves
        if (sounding[i] >= 0) MIDI.sendNoteOff(sounding[i], 0, channel);
        MIDI.sendNoteOn(n, strumVelocity, channel);
        sounding[i] = n;
      }
    } else if (!strum[i] && lastStrum[i]) {
      // jst released: stop note
      if (sounding[i] >= 0) {
        MIDI.sendNoteOff(sounding[i], 0, channel);
        sounding[i] = -1;
      }
    }
    lastStrum[i] = strum[i];
  }
}

void readVolumes() {
  chordVelocity = map(analogRead(chordPot), 0, 1023, 1, 127); //maps range of potentiometers (0-1023) onto the MIDI volume range (1-127)
  strumVelocity = map(analogRead(strumPot), 0, 1023, 1, 127);
}

void setup() {
  //inputs and outputs and also a MIDI thing I have to have
  MIDI.begin(MIDI_CHANNEL_OFF);
  pinMode(buttondata, INPUT);
  pinMode(buttonclock, OUTPUT);
  pinMode(buttonlatch, OUTPUT);
  pinMode(strumdata, INPUT);
  pinMode(strumclock, OUTPUT);
  pinMode(strumlatch, OUTPUT);
}

void loop() {
  //declare bits arrays for strum + buttons
  bool bits[16];
  bool strum[8];
  readVolumes(); //read volumes first
  readButtons(bits); //read buttons
  updateChord(bits); //update the chord based on buttons
  playChord(); // base chord from the buttons
  readStrum(strum); //read the strum pad
  handleStrum(strum);   // strummed notes on top
  delay(2);

  //old prints/MIDI sends that I used to test the physical system:

  // Serial.print(one);   Serial.print(' ');
  // Serial.print(three); Serial.print(' ');
  // Serial.print(five);  Serial.print(' ');
  // Serial.println(seven);
  // delay(50);

  // MIDI.sendNoteOn(one, velocity, channel);
  // MIDI.sendNoteOn(three, velocity, channel);
  // MIDI.sendNoteOn(five, velocity, channel);
  // MIDI.sendNoteOn(seven, velocity, channel);
}
