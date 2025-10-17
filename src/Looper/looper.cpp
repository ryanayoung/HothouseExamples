// looper for Hothouse DIY DSP Platform
// Copyright (C) 2024 Ticktok <thedarkharlequin@gmail.com>
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <https://www.gnu.org/licenses/>.
//
// This is a port of the POD Looper Example by Ben Sergentanis
// [Source Code](https://github.com/electro-smith/DaisyExamples/tree/master/pod/Looper)

// ### Uncomment if IntelliSense can't resolve DaisySP-LGPL classes ###
// #include "daisysp-lgpl.h"

#include "daisysp.h"
#include "hothouse.h"

#define MAX_SIZE (48000 * 60 * 5) // 5 minutes of floats at 48 khz

using namespace daisysp;
using namespace daisy;

using clevelandmusicco::Hothouse;

Hothouse hw;

// led vars
Led led_1, led_2;

bool first = true;  //first loop (sets length)
bool rec   = false; //currently recording
bool play  = false; //currently playing

int                 pos = 0;
float DSY_SDRAM_BSS buf[MAX_SIZE];
int                 mod    = MAX_SIZE;
int                 len    = 0;
float               drywet = 0;
bool                res    = false;

void ResetBuffer();
void Controls();
void UpdateLeds();


void NextSamples(float&                               output,
                 AudioHandle::InterleavingInputBuffer in,
                 size_t                               i);

static void AudioCallback(AudioHandle::InterleavingInputBuffer  in,
                          AudioHandle::InterleavingOutputBuffer out,
                          size_t                                size)
{
  float output = 0;

  Controls();
  
  for(size_t i = 0; i < size; i += 2)
  {
      NextSamples(output, in, i);

      // left and right outs
      out[i] = out[i + 1] = output;
  }
}

int main() {
  hw.Init();
  hw.SetAudioBlockSize(4);  // Number of samples handled per callback
  hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_48KHZ);
  ResetBuffer();

  led_1.Init(hw.seed.GetPin(Hothouse::LED_1), false);
  led_2.Init(hw.seed.GetPin(Hothouse::LED_2), false);

  hw.StartAdc();
  hw.StartAudio(AudioCallback);

  while (true) {
    hw.DelayMs(10);

    // Toggle effect bypass LED when footswitch is pressed

    // Call System::ResetToBootloader() if FOOTSWITCH_1 is pressed for 2 seconds
    if (hw.switches[Hothouse::FOOTSWITCH_2].Pressed()) {
      hw.CheckResetToBootloader();
    }
  }
  return 0;
}

//Resets the buffer
void ResetBuffer()
{
    play  = false;
    rec   = false;
    first = true;
    pos   = 0;
    len   = 0;
    for(int i = 0; i < mod; i++)
    {
        buf[i] = 0;
    }
    mod = MAX_SIZE;
}

void UpdateButtons()
{
    //button2 pressed
    if(hw.switches[Hothouse::FOOTSWITCH_2].RisingEdge())
    {
        if(first && rec)
        {
            first = false;
            mod   = len;
            len   = 0;
        }

        res  = true;
        play = true;
        rec  = !rec;
    }

    //button2 held
    if(hw.switches[Hothouse::FOOTSWITCH_2].TimeHeldMs() >= 1000 && res)
    {
        ResetBuffer();
        res = false;
    }

    //button1 pressed and not empty buffer
    if(hw.switches[Hothouse::FOOTSWITCH_1].RisingEdge() && !(!rec && first))
    {
        play = !play;
        rec  = false;
    }
}

//Deals with analog controls
void Controls()
{
    hw.ProcessAnalogControls();
    hw.ProcessDigitalControls();

    drywet = hw.knobs[0].Process();

    UpdateButtons();

    //leds
    led_1.Set(play == true ? 1.0f : 0.0f);
    led_2.Set(rec == true ? 1.0f : 0.0f);

    UpdateLeds();
}

void WriteBuffer(AudioHandle::InterleavingInputBuffer in, size_t i)
{
    buf[pos] = buf[pos] + in[i];
    if(first)
    {
        len++;
    }
}

void NextSamples(float&                               output,
                 AudioHandle::InterleavingInputBuffer in,
                 size_t                               i)
{
    if(rec)
    {
        WriteBuffer(in, i);
    }

    output = buf[pos];

    //automatic looptime
    if(len >= MAX_SIZE)
    {
        first = false;
        mod   = MAX_SIZE;
        len   = 0;
    }

    if(play)
    {
        pos++;
        pos %= mod;
    } else {
        pos = 0;
    }

    if(!rec)
    {
        output = (output * drywet + in[i] * (1 - drywet))*2;
    }
}

void UpdateLeds(){
  led_1.Update();
  led_2.Update();
}
