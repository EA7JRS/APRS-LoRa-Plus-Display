/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Camara OV5640 de la 3.5B-C (ver camera.h).
 */
#include "camera.h"
#include <Arduino.h>
#include "tracker_link.h"
#if defined(BOARD_LCD35B)
#include "esp_camera.h"
#endif

namespace cam {

static std::vector<uint8_t> img;
static uint32_t imgRev = 0;
static Status st;
static size_t off = 0;
static uint32_t waitOk = 0, waitErr = 0, sentAt = 0;
static int step = 0;                       // 0 begin, 1 trozos, 2 end

std::string base64(const uint8_t* d, size_t n) {
    static const char B[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string o;
    o.reserve((n + 2) / 3 * 4);
    for (size_t i = 0; i < n; i += 3) {
        const uint32_t v = (uint32_t)d[i] << 16 | (i + 1 < n ? (uint32_t)d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        o += B[v >> 18 & 63];
        o += B[v >> 12 & 63];
        o += i + 1 < n ? B[v >> 6 & 63] : '=';
        o += i + 2 < n ? B[v & 63] : '=';
    }
    return o;
}

#if defined(BOARD_LCD35B)
static bool started = false, failed = false;
bool available() { return true; }

static bool start() {
    if (started) return true;
    if (failed) return false;
    camera_config_t c = {};
    c.pin_pwdn = -1; c.pin_reset = -1; c.pin_xclk = 38;
    c.pin_sccb_sda = 8; c.pin_sccb_scl = 7;
    c.pin_d7 = 21; c.pin_d6 = 39; c.pin_d5 = 40; c.pin_d4 = 42; c.pin_d3 = 46; c.pin_d2 = 48; c.pin_d1 = 47; c.pin_d0 = 45;
    c.pin_vsync = 17; c.pin_href = 18; c.pin_pclk = 41;
    c.xclk_freq_hz = 10000000;
    c.ledc_timer = LEDC_TIMER_3;                                  // los 0 los usa la luz de fondo
    c.ledc_channel = LEDC_CHANNEL_7;
    c.pixel_format = PIXFORMAT_JPEG;
    c.frame_size = FRAMESIZE_QVGA;                                // 320x240
    c.jpeg_quality = 12;
    c.fb_count = 1;
    c.fb_location = CAMERA_FB_IN_PSRAM;
    c.grab_mode = CAMERA_GRAB_LATEST;
    const esp_err_t e = esp_camera_init(&c);
    if (e != ESP_OK) {
        failed = true;
        char b[64];
        snprintf(b, sizeof b, "No camera (error 0x%x): only the 3.5B-C has it", (unsigned)e);
        st.text = b;
        Serial.printf("[cam] %s\n", b);
        return false;
    }
    started = true;
    Serial.println("[cam] OV5640 lista");
    return true;
}

bool capture() {
    if (st.phase == SENDING) return false;
    if (!start()) { st.phase = FAILED; return false; }
    camera_fb_t* fb = esp_camera_fb_get();                        // la primera tras arrancar suele salir oscura: se tira
    if (fb && imgRev == 0) { esp_camera_fb_return(fb); delay(150); fb = esp_camera_fb_get(); }
    if (!fb) { st.phase = FAILED; st.text = "The camera gave no picture"; return false; }
    img.assign(fb->buf, fb->buf + fb->len);
    esp_camera_fb_return(fb);
    imgRev++;
    st.phase = IDLE;
    char b[48];
    snprintf(b, sizeof b, "Photo 320x240, %u bytes", (unsigned)img.size());
    st.text = b;
    return true;
}
#else
bool available() { return false; }
bool capture() { st.phase = FAILED; st.text = "This board has no camera"; return false; }
#endif

const std::vector<uint8_t>& jpeg() { return img; }
uint32_t rev() { return imgRev; }
Status status() { return st; }

bool upload() {
    if (img.empty() || st.phase == SENDING || trk::state() != trk::State::Linked) return false;
    off = 0; step = 0;
    st.phase = SENDING; st.done = 0; st.total = (uint32_t)img.size();
    st.text = "Sending the photo to the tracker...";
    sentAt = 0;
    return true;
}

void loop(const proto::Model& m) {
    if (st.phase != SENDING) return;
    const uint32_t now = millis();
    if (trk::state() != trk::State::Linked) { st.phase = FAILED; st.text = "Link lost"; return; }
    if (sentAt) {
        if (m.ssdvImgErr != waitErr) {
            st.phase = FAILED; st.text = "The tracker refused it: " + m.ssdvImgErrMsg;
            trk::send(proto::Cmd("ssdvimg").text("s", "abort").str());
            return;
        }
        if (m.ssdvImgOk == waitOk) {
            if (now - sentAt > 10000) { st.phase = FAILED; st.text = "The tracker does not answer"; trk::send(proto::Cmd("ssdvimg").text("s", "abort").str()); }
            return;
        }
        if (step == 2) { st.phase = SENT; st.text = "Photo in the tracker: OK > transmit it in SSDV mode"; return; }
    }
    waitOk = m.ssdvImgOk; waitErr = m.ssdvImgErr; sentAt = now ? now : 1;
    if (step == 0) { trk::send(proto::Cmd("ssdvimg").text("s", "begin").num("n", (uint32_t)img.size()).str()); step = 1; return; }
    if (off < img.size()) {
        const size_t n = img.size() - off < 135 ? img.size() - off : 135;
        trk::send(proto::Cmd("ssdvimg").text("s", "c").text("d", base64(img.data() + off, n)).str());
        off += n;
        st.done = (uint32_t)off;
        return;
    }
    trk::send(proto::Cmd("ssdvimg").text("s", "end").str());
    step = 2;
}

}  // namespace cam
