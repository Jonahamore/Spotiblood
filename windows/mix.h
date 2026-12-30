#pragma once
// Metadata stays on Spotify. Build one ordered context, never append the rest of
// a text search or add items to the user's existing Connect queue.
const vector<W> mixStyles = {
    L"",        L"pop",  L"rock",  L"indie rock", L"alternative rock", L"metal",     L"hip hop",
    L"rap",     L"trap", L"phonk", L"electronic", L"techno",           L"house",     L"drum and bass",
    L"ambient", L"jazz", L"r&b",   L"punk",       L"post-punk",        L"synthwave", L"k-pop"};
W mixName(W s) {
    s = lower(s);
    for (auto mark : {L" (feat", L" (with ", L" - remaster", L" - sped up", L" - slowed", L" (remaster",
                      L" - live", L" (live", L" (sped up", L" (slowed"}) {
        auto i = s.find(mark);
        if (i != W::npos)
            s.resize(i);
    }
    return s;
}
struct MixPool {
    Item seed;
    W artist, genre;
    vector<W> related;
    List pool;
    set<W> titles, ids;
    explicit MixPool(Item t, W style) : seed(t), artist(t.by.substr(0, t.by.find(L", "))), genre(style) {
        titles.insert(mixName(t.name));
        ids.insert(t.id);
        size_t n = seed.by.find(L", ");
        while (n != W::npos) {
            auto p = n + 2;
            n = seed.by.find(L", ", p);
            associate(seed.by.substr(p, n - p));
        }
    }
    void associate(W name) {
        if (name.empty() || name == L"Various Artists" || lower(name) == lower(artist) || name.size() > 100 ||
            related.size() >= 8)
            return;
        for (auto &v : related)
            if (lower(v) == lower(name))
                return;
        related.push_back(name);
    }
    void add(Item t) {
        W key = mixName(t.name);
        if (!t.id.starts_with(L"spotify:track:") || t.by.empty() || key.empty() || titles.count(key) ||
            ids.count(t.id))
            return;
        ids.insert(t.id);
        titles.insert(key);
        pool.push_back(move(t));
    }
    void tracks(const J &result, const W &required) {
        for (auto &song : get(get(result, "tracks"), "items")) {
            if (get(song, "is_playable") == false || get(song, "is_local") == true)
                continue;
            bool match = required.empty();
            for (auto &a : get(song, "artists"))
                if (lower(field(a, "name")) == lower(required))
                    match = true;
            if (!match)
                continue;
            if (!required.empty() && required == artist)
                for (auto &a : get(song, "artists"))
                    associate(field(a, "name"));
            add(parseItem(song));
        }
    }
    void readStyle(const J &details) {
        for (auto &tag : get(details, "genres"))
            if (genre.empty() && tag.is_string() && tag.get_ref<const S &>().size() <= 65)
                genre = wide(tag.get<S>());
    }
    List mix(unsigned rngSeed) const {
        List result{seed}, remaining = pool;
        mt19937 rng(rngSeed);
        shuffle(remaining.begin(), remaining.end(), rng);
        map<W, int> used;
        W last = lower(artist);
        used[last] = 1;
        while (!remaining.empty() && result.size() < 16) {
            auto best = remaining.end();
            int topScore = INT_MIN;
            for (auto it = remaining.begin(); it != remaining.end(); ++it) {
                W key = lower(it->by.substr(0, it->by.find(L", ")));
                int score = int(rng() % 40) - used[key] * 90 - (last == key ? 160 : 0);
                if (it->ms && seed.ms)
                    score -= min(45, abs(it->ms - seed.ms) / 4000);
                if (score > topScore) {
                    best = it;
                    topScore = score;
                }
            }
            last = lower(best->by.substr(0, best->by.find(L", ")));
            ++used[last];
            result.push_back(*best);
            remaining.erase(best);
        }
        return result;
    }
};
MixPool gatherMix(Item seed, W style, unsigned ticket) {
    MixPool mix(seed, style);
    auto until = GetTickCount64() + 3200;
    auto fetch = [&](S path) -> J {
        if (ticket != mixTicket || GetTickCount64() > until)
            return {};
        try {
            return spotify.api(path);
        } catch (...) {
            return {};
        }
    };
    auto searchArtist = [&](W a) {
        erase(a, L'"');
        return fetch("search?type=track&limit=10&q=" + enc(L"artist:\"" + a + L"\""));
    };
    if (!mix.artist.empty()) {
        auto raw = fetch("search?type=track%2Cartist%2Cplaylist&limit=10&q=" + enc(mix.artist));
        S aid;
        for (auto &a : get(get(raw, "artists"), "items"))
            if (lower(field(a, "name")) == lower(mix.artist)) {
                mix.readStyle(a);
                aid = str(a, "id");
                break;
            }
        mix.tracks(raw, mix.artist);
        if (mix.genre.empty() && !aid.empty())
            mix.readStyle(fetch("artists/" + encode(aid)));
        if (mix.genre.empty()) {
            // Use a style named alongside this exact artist, never a song-title match.
            for (auto &p : get(get(raw, "playlists"), "items")) {
                W label = lower(field(p, "name")), key = lower(mix.artist);
                auto ix = label.find(key);
                if (ix == W::npos || key.size() < 3)
                    continue;
                label.erase(ix, key.size());
                for (auto &ch : label)
                    if (!iswalnum(ch) && ch != L'-')
                        ch = L' ';
                label = L" " + label + L" ";
                for (auto &tag : mixStyles)
                    if (!tag.empty() && label.find(L" " + tag + L" ") != W::npos &&
                        tag.size() > mix.genre.size())
                        mix.genre = tag;
            }
        }
        if (mix.pool.size() < 3)
            mix.tracks(searchArtist(mix.artist), mix.artist);
        if (!mix.genre.empty()) {
            auto byGenre = fetch("search?type=track&limit=10&q=" + enc(L"genre:\"" + mix.genre + L"\""));
            mix.tracks(byGenre, L"");
        } else if (!aid.empty() && mix.related.size() < 2) {
            auto credits = fetch("artists/" + encode(aid) + "/albums?include_groups=appears_on&limit=10");
            for (auto &album : get(credits, "items"))
                for (auto &a : get(album, "artists"))
                    mix.associate(field(a, "name"));
        }
        for (size_t i = 0; i < min<size_t>(mix.related.size(), mix.genre.empty() ? 2 : 1); ++i) {
            W collab = mix.related[i];
            mix.tracks(searchArtist(collab), collab);
        }
    }
    return mix;
}
void beginMix(Item seed) {
    unsigned ticket = ++mixTicket;
    int session = account;
    auto style = mixStyle;
    mixBusy = true;
    if (useSDK && streamPermission && !engine && !testing)
        startSDK();
    tell(L"Подбираю похожие треки в Spotify…");
    web.push([seed, ticket, session, style] {
        MixPool mix(seed, style);
        try {
            mix = gatherMix(seed, style, ticket);
        } catch (...) {
        }
        auto tracks = mix.mix(unsigned(GetTickCount64()));
        post([ticket, session, tracks = move(tracks), style = mix.genre] {
            if (ticket != mixTicket || session != account)
                return;
            mixBusy = false;
            if (!online || tracks.empty())
                return;
            mixResults.assign(tracks.begin() + 1, tracks.end());
            J uris = J::array();
            for (auto &t : tracks)
                uris.push_back(utf(t.id));
            remote = true;
            running = !useSDK;
            current = tracks[0];
            lengthMs = current.ms;
            positionMs = 0;
            lastTick = GetTickCount64();
            command("play", L"PUT", {{"uris", uris}});
            tell(tracks.size() == 1 ? L"Нет похожих записей. Включаю выбранный трек."
                                    : L"Умный микс · " + to_wstring(tracks.size()) + L" треков" +
                                          (style.empty() ? L"" : L" · " + style));
        });
    });
}
