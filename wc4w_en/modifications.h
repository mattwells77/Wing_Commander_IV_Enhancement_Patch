/*
The MIT License (MIT)
Copyright © 2025 Matt Wells

Permission is hereby granted, free of charge, to any person obtaining a copy of this
software and associated documentation files (the “Software”), to deal in the
Software without restriction, including without limitation the rights to use, copy,
modify, merge, publish, distribute, sublicense, and/or sell copies of the Software,
and to permit persons to whom the Software is furnished to do so, subject to the
following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED,
INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A
PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT
HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE
OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
*/

#pragma once

void Modifications_GeneralFixes();
void Modifications_Display();

void Modifications_Joystick();
void Modifications_Mouse();
void Modifications_Keyboard();
void Modifications_Controller_Enhancements();

void Modifications_ObjectRotation();
void Modifications_Music();
void Modifications_Movies();
void Modifications_Keyboard_ESC_To_Exit();
void Modifications_Replay_Last_Mission();
void Modifications_Hanger_Bay_Always_Visible();

void Set_WindowActive_State(BOOL isActive);

#ifndef VERSION_WC4_DVD
void Music_Class_Destructor();
#endif

void Palette_Update_Main(BYTE* p_pal_buff, BYTE offset, DWORD num_entries);

extern bool is_Music_Player_Initializing;
