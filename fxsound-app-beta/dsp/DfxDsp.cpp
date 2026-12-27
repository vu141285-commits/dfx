/*
FxSound
Copyright (C) 2025  FxSound LLC

Contributors:
	www.theremino.com (2025)
	
This program is free software: you can redistribute it and/or modify
it under the terms of the GNU Affero General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU Affero General Public License for more details.

You should have received a copy of the GNU Affero General Public License
along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/
#include "DfxDsp.h"
#include "u_DfxDsp.h"

// === [YMusic EQ Studio Hook] Live L/R Swap, Balance & 3D/8D Spatial Orbit ===
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>

namespace ym_fx {
  struct Config {
    bool swap_lr = false;
    float balance = 0.0f;       // -1..+1
    bool spatial_enabled = false;
    bool auto_orbit = true;
    float orbit_speed = 0.14f;  // rev/sec
    float manual_angle = 0.0f;  // degrees -180..+180
    float room_width = 1.25f;   // 1.0..1.6 M/S stereo width
  };

  static Config g_cfg;
  static int g_bps = 16;
  static int g_nch = 2;
  static int g_srate = 48000;
  static ULONGLONG g_last_poll_ms = 0;
  static double g_phase_rad = 0.0;

  static inline float clampf(float v, float lo, float hi) {
    return (v < lo) ? lo : ((v > hi) ? hi : v);
  }

  static void pollConfig() {
    ULONGLONG now = GetTickCount64();
    if (g_last_poll_ms != 0 && (now - g_last_poll_ms) < 50) return;
    g_last_poll_ms = now;

    wchar_t appData[MAX_PATH] = {0};
    DWORD len = GetEnvironmentVariableW(L"APPDATA", appData, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return;

    wchar_t iniPath[MAX_PATH] = {0};
    swprintf_s(iniPath, L"%s\\FxSound\\ymusic_dsp.ini", appData);
    FILE* f = nullptr;
    if (_wfopen_s(&f, iniPath, L"r") != 0 || !f) return;

    char line[256];
    Config next = g_cfg;
    while (fgets(line, sizeof(line), f)) {
      if (line[0] == '#' || line[0] == ';' || line[0] == '\r' || line[0] == '\n') continue;
      char* eq = strchr(line, '=');
      if (!eq) continue;
      *eq = '\0';
      const char* k = line;
      const char* v = eq + 1;
      if (strcmp(k, "swap_lr") == 0) next.swap_lr = atoi(v) != 0;
      else if (strcmp(k, "balance") == 0) next.balance = clampf((float)atof(v), -1.0f, 1.0f);
      else if (strcmp(k, "spatial_enabled") == 0) next.spatial_enabled = atoi(v) != 0;
      else if (strcmp(k, "auto_orbit") == 0) next.auto_orbit = atoi(v) != 0;
      else if (strcmp(k, "orbit_speed") == 0) next.orbit_speed = clampf((float)atof(v), 0.02f, 0.6f);
      else if (strcmp(k, "manual_angle") == 0) next.manual_angle = clampf((float)atof(v), -180.0f, 180.0f);
      else if (strcmp(k, "room_width") == 0) next.room_width = clampf((float)atof(v), 1.0f, 1.7f);
    }
    fclose(f);
    g_cfg = next;
  }

  static void applyStereoFloat(short int* samples, int frames) {
    if (!samples || frames <= 0 || g_nch < 2) return;
    pollConfig();

    const bool needSwap = g_cfg.swap_lr;
    const bool needBal  = std::fabs(g_cfg.balance) >= 0.01f;
    const bool need3d   = g_cfg.spatial_enabled;
    if (!needSwap && !needBal && !need3d) return;

    float* buf = reinterpret_cast<float*>(samples);
    const int stride = g_nch;
    const float balL = g_cfg.balance > 0.0f ? (1.0f - g_cfg.balance) : 1.0f;
    const float balR = g_cfg.balance < 0.0f ? (1.0f + g_cfg.balance) : 1.0f;
    const double twoPi = 6.283185307179586;
    const double stepRad = (g_srate > 0 ? (twoPi * g_cfg.orbit_speed) / g_srate : 0.0);
    const float width = g_cfg.room_width;

    for (int i = 0; i < frames; ++i) {
      float l = buf[i * stride];
      float r = buf[i * stride + 1];

      if (needSwap) { float tmp = l; l = r; r = tmp; }
      if (needBal) { l *= balL; r *= balR; }

      if (need3d) {
        // 1) M/S stereo width expansion
        float mid  = 0.5f * (l + r);
        float side = 0.5f * (l - r) * width;
        l = mid + side;
        r = mid - side;

        // 2) Smooth equal-power 3D/8D panning matching radar orientation
        double rad = g_cfg.auto_orbit ? g_phase_rad : (g_cfg.manual_angle * twoPi / 360.0);
        float pan = (float)std::sin(rad); // -1 Left .. +1 Right
        float ang = (pan + 1.0f) * 0.785398163397f;
        float gL = std::cos(ang) * 1.12f;
        float gR = std::sin(ang) * 1.12f;
        l *= gL;
        r *= gR;
        if (g_cfg.auto_orbit) {
          g_phase_rad += stepRad;
          if (g_phase_rad >= twoPi) g_phase_rad -= twoPi;
        }
      }

      buf[i * stride]     = clampf(l, -0.99f, 0.99f);
      buf[i * stride + 1] = clampf(r, -0.99f, 0.99f);
    }
  }
} // namespace ym_fx
// === [/YMusic EQ Studio Hook] ===

DfxDsp::DfxDsp()
{
	data_ = new DfxDspPrivate();
}


DfxDsp::~DfxDsp()
{
	delete data_;
}

void DfxDsp::powerOn(bool on)
{
	data_->powerOn(on);
}

bool DfxDsp::isPowerOn()
{
	return data_->isPowerOn();
}

float DfxDsp::getEffectValue(Effect effect)
{
	return data_->getEffectValue(effect);
}

void DfxDsp::setEffectValue(Effect effect, float value)
{
	data_->setEffectValue(effect, value);
}

int DfxDsp::loadPreset(std::wstring preset_file_full_path)
{
	return data_->loadPreset(preset_file_full_path);
}

int DfxDsp::savePreset(std::wstring preset_name, std::wstring preset_file_full_path)
{
	return data_->savePreset(preset_name, preset_file_full_path);
}

int DfxDsp::exportPreset(std::wstring preset_source_file_full_path, std::wstring preset_name, std::wstring preset_export_path)
{
	return data_->exportPreset(preset_source_file_full_path, preset_name, preset_export_path);
}

void DfxDsp::eqOn(bool on)
{
	data_->eqOn(on);
}

int DfxDsp::getNumEqBands()
{
	return data_->getNumEqBands();
}

DfxPreset DfxDsp::getPresetInfo(std::wstring preset_file_full_path)
{
	return data_->getPresetInfo(preset_file_full_path);
}

unsigned long DfxDsp::getTotalAudioProcessedTime()
{
	return data_->getTotalAudioProcessedTime();
}

void DfxDsp::resetTotalAudioProcessedTime()
{
	data_->resetTotalAudioProcessedTime();
}

int DfxDsp::setSignalFormat(int i_bps, int i_nch, int i_srate, int i_valid_bits)
{
	if (data_->being_destroyed_)
	{
		return OKAY;
	} else
	{
		ym_fx::g_bps = i_bps;
ym_fx::g_nch = i_nch;
ym_fx::g_srate = i_srate;
return data_->setSignalFormat(i_bps, i_nch, i_srate, i_valid_bits);
	}
}

int DfxDsp::processAudio(short int *si_input_samples, short int *si_output_samples, int i_num_sample_sets, int i_check_for_duplicate_buffers)
{
	if (data_->being_destroyed_)
	{
		return OKAY;
	}
	else
	{
		int ym_ret = data_->processAudio(si_input_samples, si_output_samples, i_num_sample_sets, i_check_for_duplicate_buffers);
ym_fx::applyStereoFloat(si_output_samples, i_num_sample_sets);
return ym_ret;
	}
}

float DfxDsp::getBalance()
{
	return data_->getBalance();
}

void DfxDsp::setBalance(float gain_db)
{
	data_->setBalance(gain_db);
}

float DfxDsp::getNormalization()
{
	return data_->getNormalization();
}

void DfxDsp::setNormalization(float gain_db)
{
	data_->setNormalization(gain_db);
}

float DfxDsp::getVolumeLeveling()
{
	return data_->getVolumeLeveling();
}

void DfxDsp::setVolumeLeveling(float gain_db)
{
	data_->setVolumeLeveling(gain_db);
}

float DfxDsp::getMasterGain()
{
	return data_->getMasterGain();
}

void DfxDsp::setMasterGain(float gain_db)
{
	data_->setMasterGain(gain_db);
}

float DfxDsp::getFilterQ()
{
	return data_->getFilterQ();
}

void DfxDsp::setFilterQ(float q_multiplier)
{
	data_->setFilterQ(q_multiplier);
}

void DfxDsp::setNumBands(int num_bands)
{
	data_->setNumBands(num_bands);
}

float DfxDsp::getEqBandFrequency(int band_num)
{
	return data_->getEqBandFrequency(band_num);
}

void DfxDsp::setEqBandFrequency(int band_num, float freq)
{
    data_->setEqBandFrequency(band_num, freq);
}

void DfxDsp::getEqBandFrequencyRange(int band_num, float* min_freq, float* max_freq)
{
    data_->getEqBandFrequencyRange(band_num, min_freq, max_freq);
}

bool DfxDsp::getDefaultEqBandFrequency(int band_num, float* freq)
{
    return data_->getDefaultEqBandFrequency(band_num, freq);
}

float DfxDsp::getEqBandBoostCut(int band_num)
{
	return data_->getEqBandBoostCut(band_num);
}

void DfxDsp::setEqBandBoostCut(int band_num, float boost)
{
	data_->setEqBandBoostCut(band_num, boost);
}

void DfxDsp::getSpectrumBandValues(float* rp_band_values, int i_array_size)
{
    data_->getSpectrumBandValues(rp_band_values, i_array_size);
}

