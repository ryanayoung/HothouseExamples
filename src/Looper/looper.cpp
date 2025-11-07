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
#include <cstring>
#include <cstdio>
#include <cmath>
#include <vector>
#include <algorithm>
#include <numeric>
#include "daisysp.h"
#include "hothouse.h"
#include "addon_board.h"

#define MAX_SIZE (48000 * 60 * 5) // 5 minutes of floats at 48 khz

using namespace daisysp;
using namespace daisy;

using clevelandmusicco::Hothouse;

Hothouse hw;
MidiAddon hwmidi;

// led vars
Led led_1, led_2;

bool first  = true;  //first loop (sets length)
bool rec    = false; //currently recording
bool play   = false; //currently playing
bool arm1    = false;
bool arm2    = false;
bool internal_tempo_en = false;
bool counting = false;
bool quarternote_blink = false;
bool downbeat_blink = false;
bool tic_ms    = false;

int         pos      = 0;
float       DSY_SDRAM_BSS buf[MAX_SIZE];
int         mod      = MAX_SIZE;
int         len      = 0;
float       drywet   = 0;
bool        res      = false;
uint32_t    millis  = 0;
uint32_t    starttime         = 0;
uint16_t    beatcount         = 0;
uint8_t     quarter_counter   = 0;

int    timediff          = 0;
uint16_t    bpm               = 120;
uint32_t    noteTime          = 0;
std::vector<int> average_vector(24);

void ResetBuffer();
void Controls();
void UpdateLeds();

void Callback(void* data)
{
   millis++;
   tic_ms = not tic_ms;
}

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

// Typical Switch case for Message Type.
void HandleMidiMessage(MidiEvent m)
{
   switch(m.type)
   {
      case SystemRealTime:
      {
         //TODO: 
         //if transport start zero out quarter_counter
         //if midi timout run according to internal bpm
         //add tap tempo

         timediff = (millis - starttime); 

         char        buff[512];
         sprintf(buff,
            "System Real Time Event:\tchannel: %d\ttimediff: %d\tbeatcount: %d\tbpm: %d\r\n",
            m.channel,
            noteTime,
            beatcount,
            bpm
            );
         if(not counting){
            starttime = millis;
            counting = true;
            beatcount = 1;
         }
         else{
            beatcount++;
            if(beatcount >= 24){
               noteTime = millis - starttime;
               counting = false;
               quarternote_blink = not quarternote_blink;
               bpm = 106666666/noteTime;
               hw.seed.usb_handle.TransmitInternal((uint8_t *)buff, strlen(buff));
               if(quarternote_blink){
                  downbeat_blink = not quarter_counter;
                  quarter_counter++;
                  if(quarter_counter > 3){
                     quarter_counter = 0;
                  }
               }
            }
         }
      }
      break;
      case ControlChange:
      {
         ControlChangeEvent p = m.AsControlChange();
         //if(p.control_number == 51)
         //{
         //   quarter_counter = 0;
         //}
         char        buff[512];
         sprintf(buff,
              "Control Change Event Received:\t%d\t%d\t%d\r\n",
              p.channel,
              p.control_number,
              p.value
              );
         hw.seed.usb_handle.TransmitInternal((uint8_t *)buff, strlen(buff));
      }
      break;
      case ChannelMode:
      {
         ChannelModeEvent p = m.AsChannelMode();
         char        buff[512];
         sprintf(buff,
              "Channel Mode Event Received:\t%d\t%d\t%d\r\n",
              p.channel,
              p.event_type,
              p.value
              );
         hw.seed.usb_handle.TransmitInternal((uint8_t *)buff, strlen(buff));
      }
      break;
      default: 
      {
         char        buff[512];
         sprintf(buff,
              "Message Type:\t%d\r\n",
              m.type);
         hw.seed.usb_handle.TransmitInternal((uint8_t *)buff, strlen(buff));

         break;
      }
   } 
}


int main() {
   hw.Init();
   hw.SetAudioBlockSize(4);  // Number of samples handled per callback
   hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_48KHZ);
   ResetBuffer();
   hwmidi.InitMidi();
   TimerHandle    tim3;
   TimerHandle::Config tim_cfg;
   tim_cfg.periph          = TimerHandle::Config::Peripheral::TIM_3;
   tim_cfg.enable_irq      = true;
   auto tim_target_freq    = 1000000;
   auto tim_base_freq      = System::GetPClk2Freq();
   tim_cfg.period          = tim_base_freq / tim_target_freq;
   tim3.Init(tim_cfg);
   tim3.SetCallback(Callback);
   tim3.Start();
   

   led_1.Init(hw.seed.GetPin(Hothouse::LED_1), false);
   led_2.Init(hw.seed.GetPin(Hothouse::LED_2), false);

   hw.StartAdc();
   hw.StartAudio(AudioCallback);
   hwmidi.midi.StartReceive();

   hw.seed.StartLog();
   hw.seed.PrintLine("===============================");
   hw.seed.PrintLine("Log Starting");
   hw.seed.PrintLine("===============================");

   while (true) {
      hwmidi.midi.Listen();
      // Handle MIDI Events
      while(hwmidi.midi.HasEvents())
      {
         HandleMidiMessage(hwmidi.midi.PopEvent());
      }

      // Toggle effect bypass LED when footswitch is pressed
      // Call System::ResetToBootloader() if FOOTSWITCH_2 and FOOTSWITCH_1 is pressed for 2 seconds
      if (hw.switches[Hothouse::FOOTSWITCH_2].Pressed()) {
         hw.CheckResetToBootloader();
      }

      if (internal_tempo_en)
      {
         hwmidi.midi.StartReceive();
         char        buff[512];
         
         noteTime = (60000000)/bpm;
         if(not counting){
            starttime = millis;
            counting = true;
         }
         else{
            if(timediff >= noteTime){
               counting = false;
               quarternote_blink = not quarternote_blink;
               downbeat_blink = not quarter_counter;
               if(quarter_counter > 8)
                  quarter_counter = 0;
            }
         }
       if(tic_ms){
         tic_ms = false;        
         timediff = millis - starttime;
         sprintf(buff,
            "internal_tempo reset:\t%d\t\t%d\t\t%d\t\t%d\t\t%d\r\n",
            millis,
            noteTime,
            bpm,
            quarternote_blink,
            downbeat_blink
            );
         hw.seed.usb_handle.TransmitInternal((uint8_t *)buff, strlen(buff));
       }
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
   arm1  = false;
   arm2  = false;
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
   Hothouse::ToggleswitchPosition switch1_pos = hw.GetToggleswitchPosition(Hothouse::TOGGLESWITCH_1);
   switch(switch1_pos)
   {
      case  0:
         internal_tempo_en = true;
         break;
      default: 
         internal_tempo_en = false;
         

   }
   //button2 pressed
   if(hw.switches[Hothouse::FOOTSWITCH_2].RisingEdge())
   {
      arm2 = not arm2;
   }
   if(arm2 && downbeat_blink)
   {
     if(first && rec)
     {
         first = false;
         mod   = len;
         len   = 0;
     }

     res    = true;
     play   = true;
     rec    = !rec;
     arm2    = false;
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
      arm1   = not arm1;
   }
   if(arm1 && not counting)
   {
      play  = !play;
      rec   = false;
      arm1   = false;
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
    led_1.Set(((play == true) && quarternote_blink) ? 1.0f : 0.0f);
    led_2.Set(((rec == true) || ((play == true) && downbeat_blink)) ? 1.0f : 0.0f);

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


