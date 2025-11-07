#include "daisy_seed.h"

namespace daisy
{

class MidiAddon
{
 public:
   void InitMidi();
   MidiUartHandler midi;
};//class MidiAddon

}// namespace looper
