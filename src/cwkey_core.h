/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Manipulador telegrafico de la pantalla, la parte sin Arduino (se prueba en el PC): manipulador automatico iambico A / B
 * o vertical, decodificador para ver lo que se manda y la orden de manipulacion remota del tracker
 * ({"c":"k","t":ms,"d":0|1}, docs/BLE_CONTROL.md del firmware). Es el mismo manipulador que el de la app Android
 * (core/Cw.kt): raya = 3 puntos, espacio entre elementos = 1 punto; apretando las dos palas alterna punto y raya; en el B
 * se recuerda la pala contraria pulsada durante un elemento aunque se suelte.
 */
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace cwk {

enum Mode : uint8_t { STRAIGHT = 0, IAMBIC_A = 1, IAMBIC_B = 2 };

inline const char* modeName(int m) { return m == STRAIGHT ? "Straight" : m == IAMBIC_A ? "Iambic A" : "Iambic B"; }
inline int clampWpm(int w) { return w < 5 ? 5 : w > 60 ? 60 : w; }
inline uint32_t ditMs(int wpm) { return 1200u / (uint32_t)clampWpm(wpm); }

// tabla de Morse (la de la app): letra -> puntos y rayas
struct Sym { char c; const char* p; };
inline const Sym* table(size_t& n) {
    static const Sym T[] = {
        {'A', ".-"}, {'B', "-..."}, {'C', "-.-."}, {'D', "-.."}, {'E', "."}, {'F', "..-."}, {'G', "--."}, {'H', "...."},
        {'I', ".."}, {'J', ".---"}, {'K', "-.-"}, {'L', ".-.."}, {'M', "--"}, {'N', "-."}, {'O', "---"}, {'P', ".--."},
        {'Q', "--.-"}, {'R', ".-."}, {'S', "..."}, {'T', "-"}, {'U', "..-"}, {'V', "...-"}, {'W', ".--"}, {'X', "-..-"},
        {'Y', "-.--"}, {'Z', "--.."},
        {'0', "-----"}, {'1', ".----"}, {'2', "..---"}, {'3', "...--"}, {'4', "....-"}, {'5', "....."}, {'6', "-...."},
        {'7', "--..."}, {'8', "---.."}, {'9', "----."},
        {'.', ".-.-.-"}, {',', "--..--"}, {'?', "..--.."}, {'/', "-..-."}, {'=', "-...-"}, {'+', ".-.-."}, {'-', "-....-"},
        {'@', ".--.-."}, {'(', "-.--."}, {')', "-.--.-"}, {':', "---..."}, {'\'', ".----."}, {'"', ".-..-."}, {'!', "-.-.--"},
    };
    n = sizeof T / sizeof T[0];
    return T;
}
inline const char* pattern(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 32);
    size_t n;
    const Sym* t = table(n);
    for (size_t i = 0; i < n; i++) if (t[i].c == c) return t[i].p;
    return nullptr;
}
inline char charOf(const std::string& p) {
    size_t n;
    const Sym* t = table(n);
    for (size_t i = 0; i < n; i++) if (p == t[i].p) return t[i].c;
    return 0;
}

// Manipulador automatico: llamar a update() a menudo (cada 1-2 ms) con el estado de las palas; devuelve la linea de manipulacion
class Keyer {
public:
    Keyer(int wpm = 20, Mode m = IAMBIC_B) : wpm_(clampWpm(wpm)), mode_(m) {}
    void setWpm(int w) { wpm_ = clampWpm(w); }
    int wpm() const { return wpm_; }
    void setMode(Mode m) { mode_ = m; reset(); }
    Mode mode() const { return mode_; }
    void reset() { st_ = IDLE; ditMem_ = dahMem_ = false; elem_ = ' '; }
    // lo que esta mandando ahora: '.', '-' o ' ' (entre elementos o parado)
    char element() const { return st_ == MARK ? elem_ : ' '; }

    bool update(uint32_t now, bool dit, bool dah) {
        if (mode_ == STRAIGHT) return dit || dah;
        const uint32_t d = ditMs(wpm_);
        if (mode_ == IAMBIC_B && st_ != IDLE) {            // solo se recuerda la pala contraria
            if (elem_ == '-' && dit) ditMem_ = true;
            if (elem_ == '.' && dah) dahMem_ = true;
        }
        if (st_ == MARK && (int32_t)(now - until_) >= 0) { st_ = SPACE; until_ += d; }
        if (st_ == SPACE && (int32_t)(now - until_) >= 0) st_ = IDLE;
        if (st_ == IDLE) {
            const bool wDit = dit || ditMem_, wDah = dah || dahMem_;
            ditMem_ = dahMem_ = false;
            char next = 0;
            if (wDit && wDah) next = elem_ == '.' ? '-' : '.';
            else if (wDit) next = '.';
            else if (wDah) next = '-';
            if (next) {
                elem_ = next;
                st_ = MARK;
                until_ = now + (next == '.' ? d : 3 * d);
            }
        }
        return st_ == MARK;
    }

private:
    enum St : uint8_t { IDLE, MARK, SPACE };
    int wpm_;
    Mode mode_;
    St st_ = IDLE;
    uint32_t until_ = 0;
    char elem_ = ' ';
    bool ditMem_ = false, dahMem_ = false;
};

// Decodificador por los tiempos de bajada y subida; se adapta a la velocidad (tambien con manipulador vertical).
// tick() devuelve lo que se ha completado (' ' = espacio entre palabras)
class Decoder {
public:
    explicit Decoder(int wpm = 20) : dit_((double)ditMs(wpm)) {}
    int wpm() const { return (int)(1200.0 / dit_ + 0.5); }
    const std::string& pending() const { return pat_; }
    void keyDown(uint32_t t) { downAt_ = t; down_ = true; }
    void keyUp(uint32_t t) {
        if (!down_) return;
        down_ = false;
        const double mark = (double)(uint32_t)(t - downAt_);
        if (mark < 2 * dit_) { pat_ += '.'; dit_ = 0.8 * dit_ + 0.2 * mark; }
        else { pat_ += '-'; dit_ = 0.8 * dit_ + 0.2 * (mark / 3); }
        if (dit_ < 20) dit_ = 20;
        if (dit_ > 240) dit_ = 240;
        upAt_ = t; haveUp_ = true; wordDone_ = false;
        if (pat_.size() > 8) pat_.erase(0, pat_.size() - 8);
    }
    std::string tick(uint32_t t) {
        std::string out;
        if (down_ || !haveUp_) return out;
        const double gap = (double)(uint32_t)(t - upAt_);
        if (!pat_.empty() && gap > 2 * dit_) {
            const char c = charOf(pat_);
            out += c ? c : '*';
            pat_.clear();
        }
        if (!wordDone_ && pat_.empty() && gap > 5 * dit_) { out += ' '; wordDone_ = true; }
        return out;
    }

private:
    double dit_;
    std::string pat_;
    uint32_t downAt_ = 0, upAt_ = 0;
    bool down_ = false, haveUp_ = false, wordDone_ = true;
};

// Orden de manipulacion remota: la linea tiene que empezar exactamente por {"c":"k", (el tracker la atiende en la tarea de
// NimBLE sin pasar por su bucle). t = reloj de la pantalla en ms (solo importan las diferencias)
inline std::string keyLine(uint32_t t, bool down) {
    char b[48];
    snprintf(b, sizeof b, "{\"c\":\"k\",\"t\":%lu,\"d\":%d}\n", (unsigned long)t, down ? 1 : 0);
    return b;
}
inline std::string kcfgLine(int delayMs) {
    char b[48];
    snprintf(b, sizeof b, "{\"c\":\"kcfg\",\"delay\":%d}\n", delayMs < 0 ? 0 : delayMs > 1000 ? 1000 : delayMs);
    return b;
}

// Anti-rebote de una entrada: cambia cuando lleva 'ms' estable
class Debounce {
public:
    explicit Debounce(uint32_t ms = 4) : ms_(ms) {}
    bool update(uint32_t now, bool raw) {
        if (raw != cand_) { cand_ = raw; since_ = now; }
        else if (raw != out_ && (uint32_t)(now - since_) >= ms_) out_ = raw;
        return out_;
    }
    bool value() const { return out_; }

private:
    uint32_t ms_, since_ = 0;
    bool cand_ = false, out_ = false;
};

}  // namespace cwk
