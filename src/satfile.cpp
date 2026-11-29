/*
 * Copyright (C) 2026 Manuel - EA7JRS
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Archivo de satelites del modo SAT (ver satfile.h).
 */
#include "satfile.h"
#include <algorithm>
#include <cstdlib>
#include <vector>

namespace satfile {

namespace {
// campo i de "S|a|b|c|d" (0 = "S")
std::string field(const std::string& line, int i) {
    size_t p = 0;
    for (int k = 0; k < i; k++) {
        p = line.find('|', p);
        if (p == std::string::npos) return "";
        p++;
    }
    const size_t e = line.find('|', p);
    return line.substr(p, e == std::string::npos ? std::string::npos : e - p);
}
}  // namespace

Filtered filter(const std::string& text, const std::string& groups, const std::set<int>& favorites, size_t maxBytes) {
    Filtered r;
    std::string head;
    std::vector<std::vector<std::string>> body;     // de cada satelite, sus lineas sin '\r'
    size_t p = 0;
    while (p < text.size()) {
        size_t e = text.find('\n', p);
        if (e == std::string::npos) e = text.size();
        std::string l = text.substr(p, e - p);
        while (!l.empty() && l.back() == '\r') l.pop_back();
        if (l.compare(0, 2, "S|") == 0) body.push_back({l});
        else if (!body.empty()) { if (!l.empty()) body.back().push_back(l); }
        else if (!l.empty() && l[0] == '#') head += l + "\n";
        p = e + 1;
    }
    r.total = (int)body.size();
    // rango: 2 favorito, 1 de los grupos, 0 fuera
    std::vector<std::pair<int, size_t>> chosen;
    for (size_t i = 0; i < body.size(); i++) {
        const std::string& s = body[i][0];
        const int id = atoi(field(s, 1).c_str());
        int rank = 0;
        if (favorites.count(id)) rank = 2;
        else if (groups.empty()) rank = 1;
        else {
            const std::string cat = field(s, 3);
            std::string g = field(s, 4);
            if (cat == "L") g += 'l';
            if (cat == "G") g += 'g';
            for (char c : groups) if (g.find(c) != std::string::npos) { rank = 1; break; }
        }
        if (rank) chosen.push_back({rank, i});
    }
    std::stable_sort(chosen.begin(), chosen.end(), [](const std::pair<int, size_t>& a, const std::pair<int, size_t>& b) { return a.first > b.first; });
    r.text = head;
    for (const auto& c : chosen) {
        std::string t;
        for (const std::string& l : body[c.second]) t += l + "\n";
        if (r.text.size() + t.size() > maxBytes) { r.dropped++; continue; }
        r.text += t;
        r.count++;
    }
    return r;
}

const char* check(const std::string& text, size_t maxBytes) {
    if (text.size() < 200) return "The file is too short";
    if (text.size() > maxBytes) return "The file is too big for the tracker";
    if (text.compare(0, 2, "S|") != 0 && text.find("\nS|") == std::string::npos) return "It is not a satellite file";
    return nullptr;
}

std::string stamp(const std::string& text) {
    const size_t e = text.find('\n');
    std::string first = text.substr(0, e);
    while (!first.empty() && (first.back() == '\r' || first.back() == ' ')) first.pop_back();
    if (first.empty() || first[0] != '#') return "";
    const size_t sp = first.find_last_of(' ');
    if (sp == std::string::npos) return "";
    const std::string s = first.substr(sp + 1);
    return s.size() >= 10 && s[4] == '-' && s[7] == '-' ? s : "";
}

}  // namespace satfile
