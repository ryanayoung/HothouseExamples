#include "addon_board.h"

#include "optional"

using namespace daisy;
using daisy::System;

void MidiAddon::InitMidi()
{
    MidiUartHandler::Config midi_config;
    midi.Init(midi_config);
}
