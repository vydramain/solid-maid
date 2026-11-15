// Host stand-ins for the PDK contract functions the console provides when it
// loads a disc. The host has no console, so the linked units need something to
// call; these are never exercised by the pure-logic tests.

#include "pdk/rv_pdko.h"
#include "pdk/rv_err.h"
#include "pdk/ca/rv_ca.h"
#include "pdk/cd/rv_cd.h"

#include "sm_pdk_stubs.hpp"

sm_stub_console g_stub;

namespace {
int g_fake_ca, g_fake_cd;
}

extern "C" {

rv_ca *rv_pdko_ca(rv_pdko *) {
  return g_stub.console ? reinterpret_cast<rv_ca *>(&g_fake_ca) : nullptr;
}

rv_cd *rv_pdko_cd(rv_pdko *) {
  return g_stub.console ? reinterpret_cast<rv_cd *>(&g_fake_cd) : nullptr;
}

rv_cv *rv_pdko_cv(rv_pdko *) {
  return nullptr;
}

rv_istate rv_cio_iport_state(rv_cio *, int64_t) {
  return rv_istate{};
}

uint64_t rv_cio_iport_abilities(rv_cio *, int64_t) {
  return 0;
}

int64_t rv_cv_frame_put(rv_cv *, const rv_primitive *) {
  return RV_ERR_INVAL;
}

int64_t rv_cv_frame_configure(rv_cv *, uint64_t, rv_color) {
  return RV_ERR_INVAL;
}

int64_t rv_cv_frame_flush(rv_cv *) {
  return RV_ERR_INVAL;
}

int64_t rv_cv_texture_max_width(rv_cv *) {
  return 0;
}

int64_t rv_cv_texture_max_height(rv_cv *) {
  return 0;
}

int64_t rv_cv_video_asset_malloc(rv_cv *, int64_t) {
  return RV_ERR_INVAL;
}

int64_t rv_cv_video_asset_write(rv_cv *, int64_t, const rv_texture *) {
  return RV_ERR_INVAL;
}

int64_t rv_cv_video_asset_free(rv_cv *, int64_t) {
  return RV_ERR_INVAL;
}

int64_t rv_cd_asset_open(rv_cd *, const char *name) {
  g_stub.opened.push_back(name);
  return RV_ERR_INVAL;
}

int64_t rv_cd_asset_size(rv_cd *, int64_t) {
  return RV_ERR_INVAL;
}

int64_t rv_cd_asset_read(rv_cd *, int64_t, void *, int64_t) {
  return RV_ERR_INVAL;
}

int64_t rv_ca_sound_asset_malloc(rv_ca *, int64_t) {
  return RV_ERR_INVAL;
}

int64_t rv_ca_sound_asset_write(rv_ca *, int64_t, const rv_sample *) {
  ++g_stub.sound_writes;
  return RV_ERR_INVAL;
}

int64_t rv_ca_sound_asset_free(rv_ca *, int64_t) {
  return RV_ERR_INVAL;
}

int64_t rv_ca_voice_setup(rv_ca *, const rv_voice_conf *) {
  return RV_ERR_INVAL;
}

int64_t rv_ca_voice_play(rv_ca *, int64_t) {
  return RV_ERR_INVAL;
}

int64_t rv_ca_voice_stop(rv_ca *, int64_t) {
  return RV_ERR_INVAL;
}

int64_t rv_ca_voice_status(rv_ca *, int64_t) {
  return RV_ERR_INVAL;
}

int64_t rv_cd_stream_play(rv_cd *, const char *name, const rv_cd_stream_conf *conf) {
  g_stub.played.push_back(name);
  g_stub.played_loop.push_back(conf ? conf->loop : -1);
  return RV_OK;
}

int64_t rv_cd_stream_queue(rv_cd *, const char *name, const rv_cd_stream_conf *) {
  g_stub.queued.push_back(name);
  return g_stub.refuse_queue ? RV_ERR_BUSY : RV_OK;
}

int64_t rv_cd_stream_stop(rv_cd *) {
  ++g_stub.stops;
  return RV_OK;
}

int64_t rv_cd_stream_switch(rv_cd *, const char *, const rv_cd_stream_conf *) {
  return RV_OK;
}

int64_t rv_cd_stream_status(rv_cd *, rv_cd_stream_info *out) {
  if (out)
    *out = rv_cd_stream_info{};
  return RV_OK;
}

int64_t rv_cd_stream_queue_status(rv_cd *, rv_cd_stream_queue_info *out) {
  if (!out)
    return RV_ERR_INVAL;
  out->pending = g_stub.pending;
  out->switches = 0;
  return RV_OK;
}

int64_t rv_ca_stream_volume(rv_ca *, int16_t l, int16_t r) {
  ++g_stub.volumes;
  g_stub.volume_l = l;
  g_stub.volume_r = r;
  return RV_OK;
}

int64_t rv_cm_card_slots(rv_cm *) {
  return RV_ERR_INVAL;
}

int64_t rv_cm_card_slot_size(rv_cm *) {
  return RV_ERR_INVAL;
}

int64_t rv_cm_card_size(rv_cm *, int64_t) {
  return RV_ERR_INVAL;
}

int64_t rv_cm_card_read(rv_cm *, int64_t, void *, int64_t) {
  return RV_ERR_INVAL;
}

int64_t rv_cm_card_write(rv_cm *, int64_t, const void *, int64_t) {
  return RV_ERR_INVAL;
}

} // extern "C"
