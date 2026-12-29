#pragma once
// Local .lrc only. Never look up or send lyrics to a third party.
using Lines = vector<pair<int, W>>;
Lines lyrics;
W lyricId;
int visual = 0;
Lines readLrc(S data) {
    if (data.starts_with("\xef\xbb\xbf"))
        data.erase(0, 3);
    Lines out;
    istringstream input(data);
    S row;
    while (getline(input, row) && out.size() < 12000) {
        if (!row.empty() && row.back() == '\r')
            row.pop_back();
        size_t i = 0;
        vector<int> tags;
        while (i < row.size() && row[i] == '[') {
            auto end = row.find(']', i);
            if (end == S::npos)
                break;
            int min = 0, sec = 0, ms = 0;
            S tag = row.substr(i + 1, end - i - 1);
            if (sscanf_s(tag.c_str(), "%4d:%2d", &min, &sec) < 2 || min < 0 || sec < 0 || sec >= 60)
                break;
            auto dot = tag.find('.');
            if (dot != S::npos) {
                S part = tag.substr(dot + 1, 3) + "000";
                ms = atoi(part.substr(0, 3).c_str());
            }
            tags.push_back((min * 60 + sec) * 1000 + ms);
            i = end + 1;
        }
        if (i < row.size())
            for (int t : tags)
                out.push_back({t, wide(row.substr(i, 1024))});
    }
    stable_sort(out.begin(), out.end(), [](auto &a, auto &b) { return a.first < b.first; });
    return out;
}
void requestLyrics(W id) {
    lyrics.clear();
    lyricId = id;
    if (id.empty() || id.starts_with(L"spotify:"))
        return;
    disk.push([id] {
        fs::path p(id);
        p.replace_extension(L".lrc");
        error_code ec;
        if (fs::file_size(p, ec) > 2000000 || ec)
            return;
        auto lines = readLrc(readFile(p));
        post([id, lines = move(lines)]() mutable {
            if (lyricId == id) {
                lyrics = move(lines);
                refresh();
            }
        });
    });
}
float lyricView(float y) {
    if (current.id != lyricId)
        requestLyrics(current.id);
    if (lyrics.empty()) {
        text(remote ? L"Тексты Spotify недоступны через Web API."
                    : L"Для синхронизации положи файл .lrc с тем же именем рядом с аудио.",
             {L, y, C, 50}, 15, sub);
        return y + 82;
    }
    int at = int(upper_bound(lyrics.begin(), lyrics.end(), positionMs.load(),
                             [](int ms, auto &line) { return ms < line.first; }) -
                 lyrics.begin()) -
             1;
    for (int i = max(0, at - 2); i < min((int)lyrics.size(), at + 4); i++) {
        Box b{L, y, C, 44};
        text(lyrics[i].second, b, i == at ? 22.f : 17.f, i == at ? accent : b.hot() ? paper : sub, 700);
        hit(b, [ms = lyrics[i].first] { seekTo(ms); }, L"Перейти к строке");
        y += 44;
    }
    return y + 24;
}
void waveform(float y) {
    float prev = 0;
    for (int i = 0; i < 64; i++) {
        float value = level[i], h = 3 + abs(value) * 93, step = C / 64, x = L + i * step;
        if (visual == 0)
            box({x, y + 53 - h / 2, step - 3, h}, accent, 3);
        else if (visual == 1) {
            if (i)
                stroke(x - step, y + 53 - prev * 49, x, y + 53 - value * 49, accent, 3);
            prev = value;
        } else
            for (int j = 0; j < min(11, int(h / 6) + 1); j++)
                box({x, y + 91 - j * 8, step - 3, 5}, j > 7 ? 0xffb4b8 : accent, 1);
    }
}
