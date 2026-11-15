// Recording state of the host PDK stubs (tests/sm_pdk_stubs.cpp). A test sets
// `console` to give the sound unit non-null ca/cd handles, then reads back what
// it called.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct sm_stub_console {
    bool console = false;           // rv_pdko_ca / rv_pdko_cd return non-null
    int64_t pending = 0;            // what rv_cd_stream_queue_status reports
    bool refuse_queue = false;      // rv_cd_stream_queue answers an error
    std::vector<std::string> opened;  // rv_cd_asset_open names
    std::vector<std::string> played;  // rv_cd_stream_play names
    std::vector<int64_t> played_loop; // conf->loop of each play
    std::vector<std::string> queued;  // rv_cd_stream_queue names, refused ones too
    int stops = 0;                  // rv_cd_stream_stop calls
    int volumes = 0;                // rv_ca_stream_volume calls
    int16_t volume_l = 0, volume_r = 0;
    int sound_writes = 0;           // rv_ca_sound_asset_write calls

    void reset() { *this = sm_stub_console{}; }
};

extern sm_stub_console g_stub;
