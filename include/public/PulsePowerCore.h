#pragma once

bool  PulsePower_begin();
bool  PulsePower_update(float freq_Hz, float duty_pct);
bool  PulsePower_start();
bool  PulsePower_stop();
float PulsePower_getFreqHz();
float PulsePower_getDutyPct();
bool  PulsePower_isRunning();