// Host stand-ins for the PDK contract functions the console provides when it
// loads a disc. The host has no console, so the linked units need something to
// call; these are never exercised by the pure-logic tests.

#include "pdk/rv_pdko.h"
#include "pdk/rv_err.h"

extern "C" {

rv_ca *rv_pdko_ca(rv_pdko *) {
  return nullptr;
}

rv_cd *rv_pdko_cd(rv_pdko *) {
  return nullptr;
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

int64_t rv_cd_asset_open(rv_cd *, const char *) {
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
