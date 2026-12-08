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

#include "pch.h"

#include "libvlc_Music.h"
#include "configTools.h"
#include "wc4w.h"
#include "version.h"


LibVlc_Music* p_Music_Player = nullptr;


//____________________________________
const char* Get_Alt_Music_ConfigPath() {

    static bool config_path_set = false;
    static std::string alt_music_config_path;
    if (!config_path_set) {
        config_path_set = true;

        DWORD currentDirSize = GetCurrentDirectoryA(0, nullptr);//get the path size
        char* dirCurrent = new char[currentDirSize];
        GetCurrentDirectoryA(currentDirSize, dirCurrent);
        alt_music_config_path.assign("\\\\?\\");
        alt_music_config_path.append(dirCurrent);
        delete[] dirCurrent;
        alt_music_config_path.append("\\");

        size_t len = _countof(VER_PRODUCTNAME_STR);
        char* s_product_name = new char[len];
        size_t num_bytes = 0;
        wcstombs_s(&num_bytes, s_product_name, len, VER_PRODUCTNAME_STR, _TRUNCATE);
        alt_music_config_path.append(s_product_name);
        delete[] s_product_name;
        alt_music_config_path.append("_alt_music.ini");
        
    }
    return alt_music_config_path.c_str();
}


//_________________________________________________________
static std::string Get_Alt_Tune_Path(const char* tune_name) {

    char* pAltTunePath = new char[MAX_PATH];
    GetPrivateProfileStringA(tune_name, "path", nullptr, pAltTunePath, MAX_PATH, Get_Alt_Music_ConfigPath());
    std::string s_alt_tune_path = pAltTunePath;
    delete[] pAltTunePath;

    return s_alt_tune_path;
}


//________________________________________________________
static LONG Get_Alt_Tune_Max_Volume(const char* tune_name) {

    return GetPrivateProfileIntA(tune_name, "max_volume", 100, Get_Alt_Music_ConfigPath());
}


//_________________________________________________
static LONG Calulate_Volume(LONG vol, LONG max_vol) {
    //adjust the volume level of the tune in relation to the range of the original game volume.
    LONG volume = max_vol * vol / MUSIC_VOLUME_ORI_MAX;
    if (volume < 0)
        volume = 0;
    else if (volume > 100)
        volume = 100;


    //fix volume to better match that of the original.
    double fvol_mod = volume * 0.01f;
    fvol_mod = sin(fvol_mod * 1.57079632679489661923f);// PI/2
    volume = (LONG)(fvol_mod * 100);

    Debug_Info_Music("Calulate_Volume volume: %d %f", volume, fvol_mod);

    return volume;
}


//___________________________________________________________________
static int media_open_cb(void* opaque, void** datap, uint64_t* sizep) {
    Debug_Info_Music("LibVlc_Music: media_open_cb");

    TUNE_DATA* tune_data = static_cast<TUNE_DATA*>(opaque);
    if (!tune_data) {
        Debug_Info_Error("LibVlc_Music: media_open_cb tune_data null");
        return 1;
    }
    Debug_Info_Music("LibVlc_Music: media_open_cb buffer size: %d", tune_data->len);
    tune_data->pos = 0;
    *datap = tune_data;
    *sizep = (uint64_t)tune_data->len;
    return 0;
};


//________________________________________________________________________
static ssize_t media_read_cb(void* opaque, unsigned char* buf, size_t len) {
    Debug_Info_Music("LibVlc_Music: media_read_cb");

    TUNE_DATA* tune_data = static_cast<TUNE_DATA*>(opaque);
    if (!tune_data)
        return 0;

    if (len + tune_data->pos > tune_data->len)
        len = tune_data->len - tune_data->pos;

    if (tune_data->pos >= tune_data->len)
        return 0;

    memcpy(buf, tune_data->data + tune_data->pos, len);
    tune_data->pos += len;
    Debug_Info_Music("LibVlc_Music: media_read_cb bytes read:%d, bytes remaining: %d", len, tune_data->len - tune_data->pos);
    return len;

};


//______________________________________
static void media_close_cb(void* opaque) {
    Debug_Info_Music("LibVlc_Music: media_close_cb");

    TUNE_DATA* tune_data = static_cast<TUNE_DATA*>(opaque);
    if (tune_data)
        tune_data->pos = 0;
};


//_____________________________________________________
static int media_seek_cb(void* opaque, uint64_t offset) {
    Debug_Info_Music("LibVlc_Music: media_seek_cb");

    TUNE_DATA* tune_data = static_cast<TUNE_DATA*>(opaque);
    if (!tune_data)
        return 0;
    if (offset < (uint64_t)tune_data->len)
        tune_data->pos = (size_t)offset;
    else
        tune_data->pos = 0;
    Debug_Info_Music("LibVlc_Music: media_seek_cb new pos: %d", tune_data->pos);
    return 0;
}


//_______________________________________________________
LibVlc_Music::LibVlc_Music(MUSIC_CLASS* p_in_music_class) {
    
    for (int i = 0; i < NUM_TUNES; i++)
        tune[i] = nullptr;

    p_music_class = p_in_music_class;
    Debug_Info_Music("LibVlc_Music current:%d", p_music_class->header.current_tune);

    mediaPlayer.setEqualizer(vlc_equalizer);

    using namespace std::placeholders; // for `_1`

    mediaPlayer.eventManager().onPlaying(std::bind(&LibVlc_Music::on_play, this));
    mediaPlayer.eventManager().onStopped(std::bind(&LibVlc_Music::on_stopped, this));

    mediaPlayer.eventManager().onEncounteredError(std::bind(&LibVlc_Music::on_encountered_error, this));

    //mediaPlayer.eventManager().onTimeChanged(std::bind(&LibVlc_Music::on_time_changed, this, _1));
    //mediaPlayer.eventManager().onBuffering(std::bind(&LibVlc_Music::on_buffering, this, _1));

#if LIBVLC_VERSION_INT >= LIBVLC_VERSION(4, 0, 0, 0)
    is_stop_set = false;
    mediaPlayer.eventManager().onStopping(std::bind(&LibVlc_Movie::on_end_reached, this));
#else
    mediaPlayer.eventManager().onEndReached(std::bind(&LibVlc_Music::on_end_reached, this));
#endif
    current_tune = p_music_class->header.current_tune;
    paused = false;
    position = 0;
    is_playing = false;
    last_volume = -1;
};


//________________________________
bool LibVlc_Music::Update_Volume() {

    if (is_playing && *p_wc4_music_volume_current != last_volume) {
        if (current_tune < NUM_TUNES) {
            last_volume = *p_wc4_music_volume_current;
            Debug_Info_Music("LibVlc_Music: Update_Tune volume: %d", last_volume);
            return mediaPlayer.setVolume(Calulate_Volume(last_volume, tune[current_tune]->max_volume));
        }
    }
    return false;
}


//______________________________
bool LibVlc_Music::Update_Tune() {
    
    if (paused)
        return true;

    Update_Volume();

    if (is_playing && current_tune == p_music_class->header.requested_tune)
        return is_playing;

    if (p_music_class->header.requested_tune >= NUM_TUNES) {
        mediaPlayer.stop();
        Debug_Info_Music("LibVlc_Music: Update_Tune - stop current:%d", current_tune);
        return false;
    }

    if (tune[p_music_class->header.requested_tune] == nullptr) {
        Debug_Info_Music("LibVlc_Music: Update_Tune -  tune NOT loaded: %d", p_music_class->header.requested_tune);
        p_music_class->header.requested_tune = -1;
        return is_playing;
    }

    // if current tune is valid and set to be uninterrupted than continue playing until done.
    if (current_tune < NUM_TUNES) {
        MUSIC_FILE* music_file = &p_music_class->file[current_tune];
        if (is_playing && music_file->dont_interrupt_tune) 
            return is_playing;
    }

    // set and play next tune.
    p_music_class->header.current_tune = p_music_class->header.requested_tune;
    current_tune = p_music_class->header.current_tune;
    MUSIC_FILE* music_file = &p_music_class->file[current_tune];

    std::string alt_tune = Get_Alt_Tune_Path(tune[current_tune]->name);

    libvlc_media_t* m_vlcMedia = nullptr;
    if (GetFileAttributesA(alt_tune.c_str()) != INVALID_FILE_ATTRIBUTES) {
        Debug_Info_Music("LibVlc_Music: Update_Tune Alt New media: %s", alt_tune.c_str());
        m_vlcMedia = libvlc_media_new_path(vlc_instance, alt_tune.c_str());
        // set the max volume.
        tune[current_tune]->max_volume = Get_Alt_Tune_Max_Volume(tune[current_tune]->name);
    }
    else
        m_vlcMedia = libvlc_media_new_callbacks(vlc_instance, media_open_cb, media_read_cb, media_seek_cb, media_close_cb, tune[current_tune]);

    if (m_vlcMedia == nullptr)
        Debug_Info_Error("LibVlc_Music: Update_Tune, Media creation FAILED");
    libvlc_media_player_set_media(mediaPlayer, m_vlcMedia);

    mediaPlayer.play();
    Update_Volume();
    Debug_Info_Music("LibVlc_Music: Update_Tune - Play tune: %d", current_tune);
    return  is_playing;
}


//____________________________________________________________________________________________
bool LibVlc_Music::Load_Tune_Data(int tune_num, const char* tune_name, MUSIC_FILE* music_file) {
    
    if (tune[tune_num]) //Check if tune is already loaded.
        return true;

    Debug_Info_Music("LibVlc_Music: Load_Tune_Data tune: %d", tune_num);

    tune[tune_num] = new TUNE_DATA(music_file->file.file_size);

    if (tune_name) {
        size_t name_len = strlen(tune_name);
        if (name_len) {
            tune[tune_num]->name = new char[name_len + 1];
            strncpy_s(tune[tune_num]->name, name_len + 1, tune_name, name_len + 1);
        }
    }

    if (wc4_file_read(music_file, tune[tune_num]->data, tune[tune_num]->len) == tune[tune_num]->len)
        return true;
    Debug_Info_Error("LibVlc_Music: Load_Tune_Data FAILED tune: %d", tune_num);

    return false;
}


