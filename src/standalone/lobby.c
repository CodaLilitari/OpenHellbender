/* lobby.c - see lobby.h */
#include <SDL3/SDL.h>
#include "lobby.h"
#include "others.h"

enum { NAME = OHB_LOBBY_IDS, SHIP, TEAM, HOST, JOIN, GAME, ARENA, SIDES, DIFFICULTY, KILLS, MINUTES, BOTS, SKILL, INTERNET, OPEN, ADDRESS, GO, CANCEL, BEGIN, COPY, SAY, SETTINGS, LEAVE, FLY, ANOTHER, TO_ROOM, NOTHING,
       FOUND = OHB_LOBBY_IDS + 100 };
enum { ARENAS = 3, COUNTS = 7 };
static const char *const k_arena[ARENAS] = { "NETLVL1", "NETLVL2", "NETLVL3" }, *const k_bot[OHB_PILOTS - 1] = { "Ada", "Boris", "Clio", "Dmitri", "Edda", "Falk", "Gita" };
static const int k_kills[COUNTS] = { 0, 5, 10, 15, 20, 30, 50 }, k_minutes[COUNTS] = { 0, 3, 5, 10, 15, 20, 30 };
/* Which of these it is: another number, from the settings or the options, counts as the one below it. */
static int which(const int of[COUNTS], int is) { int i = COUNTS - 1; while (i > 0 && of[i] > is) i--; return i; }
static int arena(const OhbLobby *l) { int i = ARENAS - 1; while (i > 0 && SDL_strcasecmp(k_arena[i], l->level)) i--; return i; }

/* ---- the campaign's missions */
static int mission_of(const OhbLobby *l, const char *level) { int i = OHB_LEVELS - 1; while (i >= 0 && SDL_strcasecmp(l->campaign->level[i].level, level)) i--; return i; }
const char *ohb_lobby_place(const OhbLobby *l, const char *level) {
    static char text[96];
    const int i = mission_of(l, level);
    if (i < 0) return ohb_arena_name(level);
    const OhbLevel *is = &l->campaign->level[i];
    SDL_snprintf(text, sizeof text, "%s, mission %d of %d", l->campaign->place[is->place].planet, is->part, is->parts);
    return text;
}
const char *ohb_lobby_next(const OhbLobby *l, const char *level, int won) {
    const int i = mission_of(l, level) + (won != 0);
    return i < OHB_LEVELS && i >= (won != 0) ? l->campaign->level[i].level : NULL;
}
void ohb_lobby_level(OhbLobby *l, const char *level) {
    const int i = mission_of(l, level);
    if (l->sides == OHB_TOGETHER && i >= 0) { l->mission = i; return; }
    SDL_strlcpy(l->level, level, sizeof l->level);
    if (l->sides == OHB_TOGETHER) l->sides = OHB_EACH;   /* in an arena there is nothing to do together */
}

void ohb_lobby_begin(OhbLobby *l, OhbParty *p, const OhbCampaign *c) {
    memset(l, 0, sizeof *l);
    l->party = p, l->campaign = c, l->looks = 1, l->kills = 10, l->difficulty = l->skill = 1, l->port = OHB_PORT;
    ohb_lobby_check(l);
}
void ohb_lobby_end(OhbLobby *l) {
    ohb_router_leave(l->router), l->router = NULL, ohb_routers_wait(3000);
    for (int i = 0; i <= OHB_LOOKS; i++) ohb_hologram_free(&l->ship[i]);
}
void ohb_lobby_check(OhbLobby *l) {
    l->looks = SDL_clamp(l->looks, 1, OHB_LOOKS), l->sides = SDL_clamp(l->sides, OHB_EACH, OHB_TOGETHER);
    l->mission = SDL_clamp(l->mission, 0, OHB_LEVELS - 1), l->difficulty = SDL_clamp(l->difficulty, 0, 3);
    l->kills = SDL_clamp(l->kills, 0, 999), l->minutes = SDL_clamp(l->minutes, 0, 999);
    l->bots = SDL_clamp(l->bots, 0, OHB_PILOTS - 1), l->skill = SDL_clamp(l->skill, 0, 3), l->port = SDL_clamp(l->port, 1, 65535), l->internet = l->internet != 0;
    if (!l->name[0]) SDL_strlcpy(l->name, "Pilot", sizeof l->name);
    if (!l->level[0]) SDL_strlcpy(l->level, k_arena[0], sizeof l->level);
}
static void standard_name(const OhbLobby *l, char out[OHB_NAME]) { SDL_snprintf(out, OHB_NAME, "%.*s's game", OHB_NAME - 8, l->name); }
static OhbSetUp set_up(const OhbLobby *l) {
    const int together = l->sides == OHB_TOGETHER;
    OhbSetUp s = { { 0 }, { 0 }, (uint8_t)l->sides, together ? 0 : l->kills, together ? 0 : l->minutes * 60, (uint8_t)l->difficulty };
    if (l->game[0]) SDL_strlcpy(s.name, l->game, sizeof s.name); else standard_name(l, s.name);
    SDL_strlcpy(s.level, together ? l->campaign->level[l->mission].level : l->level, sizeof s.level);
    return s;
}
/* The host has given him a team, and he may choose another one. */
static int team(const OhbLobby *l) {
    const OhbParty *p = l->party;
    return p->on && !p->finder && p->session.me >= 0 && p->session.phase != OHB_KNOCKS ? p->session.seat[p->session.me].team : 0;
}
static OhbSeat him(const OhbLobby *l) {
    OhbSeat a = { .of = l->watches ? OHB_SEAT_FREE : OHB_SEAT_PLAYER, .looks = (uint8_t)l->looks, .team = (uint8_t)team(l), .ready = 1 };
    SDL_strlcpy(a.name, l->name, sizeof a.name);
    return a;
}

/* ---- the rows ----------------------------------------------------------- */
static void row(OhbSetting *s, OhbSetKind kind, int id, const char *label, const char *help) { s->kind = kind, s->id = id, s->label = label, s->help = help; }
static void choice(OhbSetting *s, int id, const char *label, const char *help, int value, int count, const char *shown) {
    row(s, OHB_SET_CHOICE, id, label, help), s->value = value, s->count = count;
    SDL_strlcpy(s->shown, shown, sizeof s->shown);
}
static void text(OhbSetting *s, int id, const char *label, const char *help, const char *shown, int most) {
    row(s, OHB_SET_TEXT, id, label, help), s->count = most;
    SDL_strlcpy(s->shown, shown, sizeof s->shown);
}
static void counted(OhbSetting *s, int id, const char *label, const char *help, const int of[COUNTS], int is, const char *none, const char *some) {
    char shown[32];
    if (is) SDL_snprintf(shown, sizeof shown, "%d %s", is, some); else SDL_strlcpy(shown, none, sizeof shown);
    choice(s, id, label, help, which(of, is), COUNTS, shown);
}
/* What the host chooses: before he opens the house, and in it. */
static const char *const k_sides[] = { "Each against all", "Teams", "Nobody: missions" };
static int rules_there(const OhbLobby *l) { return l->sides == OHB_TOGETHER ? 5 : 6; }
static int rules(const OhbLobby *l, int i, OhbSetting *s) {
    static const char *const skill[] = { "Beginners", "Good", "Very good", "Aces" };
    char shown[24];
    if (l->sides == OHB_TOGETHER && i != 1) switch (i) {
    case 0: choice(s, ARENA, "Mission", "One after the other from there on, as in the campaign. Each goes on with what he has left.", l->mission, OHB_LEVELS, ohb_lobby_place(l, l->campaign->level[l->mission].level)); return 1;
    case 2: choice(s, DIFFICULTY, "Difficulty", "How much the enemy takes; and on Easy you feel only half of what hits you.", l->difficulty, 4, ohb_difficulty_name(l->difficulty)); return 1;
    case 3: case 4: i++; break;                         /* no time limit; the last two rows are shared */
    default: return 0;
    }
    switch (i) {
    case 0: choice(s, ARENA, "Arena", "Eight places to begin at, and bunkers that always leave something. Close Quarters lies in caves.", arena(l), ARENAS, ohb_arena_name(l->level)); return 1;
    case 1: choice(s, SIDES, "Who against whom", "In teams nobody hurts his own. In missions all of you fly the campaign together: what one does counts for all.", l->sides, 3, k_sides[l->sides]); return 1;
    case 2: counted(s, KILLS, "Won by", "The fight is over when somebody, or his team, has destroyed so many. The next one begins right after it.", k_kills, l->kills, "Without end", "destroyed"); return 1;
    case 3: counted(s, MINUTES, "Time", "Or after so long.", k_minutes, l->minutes, "As long as it takes", "minutes"); return 1;
    case 4:
        if (l->bots) SDL_snprintf(shown, sizeof shown, "%d", l->bots); else SDL_strlcpy(shown, "None", sizeof shown);
        choice(s, BOTS, "Bots", l->sides == OHB_TOGETHER ?
               "They follow the nearest player and help in a fight. Whoever joins takes one's place when all eight seats are taken." :
               "Programs that fly along. They ask of their ships what you can ask of yours. Whoever joins takes one's place when all eight seats are taken.",
               l->bots, OHB_PILOTS, shown);
        return 1;
    case 5: choice(s, SKILL, "How good they are", "How soon they turn, how well they aim, how often they shoot.", l->skill, 4, skill[l->skill]); return 1;
    default: return 0;
    }
}
static int ship_row(const OhbLobby *l, OhbSetting *s, const char *help) { choice(s, SHIP, "Your ship", help, l->looks - 1, OHB_LOOKS, ohb_ship_name(l->looks)); return 1; }
static int team_row(const OhbLobby *l, OhbSetting *s) { choice(s, TEAM, "Your team", "Two teams, or up to four.", team(l), OHB_TEAMS, ohb_team_name[team(l) % OHB_TEAMS]); return 1; }
static int say_row(OhbSetting *s) { text(s, SAY, "Say", "A line to all of them.", "", 90), s->value = 1; return 1; }

static int home(const OhbLobby *l, int i, OhbSetting *s) {
    switch (i) {
    case 0: text(s, NAME, "Your name", "What the others know you by.", l->name, OHB_NAME - 1); return 1;
    case 1: return ship_row(l, s, "All nine fly and shoot alike. What differs is their size, and so how easily they are hit.");
    case 2: row(s, OHB_SET_SPACE, NOTHING, "", ""); return 1;
    case 3: row(s, OHB_SET_SIGN, HOST, "Host a game", "The others come to you."); return 1;
    case 4: row(s, OHB_SET_SIGN, JOIN, "Join a game", "One in the house, or anywhere, by its address."); return 1;
    default: return 0;
    }
}
static int host(const OhbLobby *l, int i, OhbSetting *s) {
    static const char *const who[] = { "This house", "The internet too" };
    char standard[OHB_NAME];
    if (!i) {
        standard_name(l, standard);
        text(s, GAME, "Name of the game", "What the others find it by.", l->game[0] ? l->game : standard, OHB_NAME - 1);
        return 1;
    }
    if (rules(l, i - 1, s)) return 1;
    i -= rules_there(l) + 1;
    if (i == 0) choice(s, INTERNET, "Who can come in", "For the internet your router is asked to let them in, as long as the game is open.", l->internet, 2, who[l->internet]);
    if (i == 1) row(s, OHB_SET_SPACE, NOTHING, "", "");
    if (i == 2) row(s, OHB_SET_SIGN, OPEN, "Open the game", "From then on they can come in.");
    return i <= 2;
}
static int join(const OhbLobby *l, int i, OhbSetting *s) {
    const OhbParty *p = l->party;
    if (i < p->founds) {
        const OhbGame *g = &p->found[i];
        row(s, OHB_SET_ENTRY, FOUND + i, g->is.name, g->is.same ? "Go there." : NULL);
        SDL_snprintf(s->shown, sizeof s->shown, "%s, %s, %d %s%s, %d ms", ohb_lobby_place(l, g->is.level), g->is.sides == OHB_BY_TEAMS ? "teams" : g->is.sides == OHB_TOGETHER ? "together" : "each against all",
                     g->is.players, g->is.players == 1 ? "player" : "players", g->is.fights ? ", being flown" : "", g->ping);
        SDL_strlcpy(s->button, g->where, sizeof s->button);
        if (!g->is.same) s->off = "It is another version of OpenHellbender: they cannot fly together.";
        return 1;
    }
    switch (i - p->founds) {
    case 0: row(s, OHB_SET_SPACE, NOTHING, "", ""); return 1;
    case 1: text(s, ADDRESS, "Address", "A number like 192.168.1.5 or a name, and a port after a colon where it is not 1996.", l->address, (int)sizeof l->address - 1); return 1;
    case 2: row(s, OHB_SET_SIGN, GO, "Go there", "Knock at that address."); if (!l->address[0]) s->off = "Type an address first."; return 1;
    default: return 0;
    }
}
static int room(const OhbLobby *l, int i, OhbSetting *s) {
    const OhbSession *g = &l->party->session;
    const int teams = g->set.sides == OHB_BY_TEAMS;
    if (g->hosts) {
        if (!i--) { row(s, OHB_SET_SIGN, BEGIN, l->sides == OHB_TOGETHER ? "Begin the mission" : "Begin the fight", "Whoever comes later flies right in."); return 1; }
        if (rules(l, i, s)) return 1;
        i -= rules_there(l);
        if (!teams && !l->way_in[0] && !i--) { row(s, OHB_SET_SPACE, NOTHING, "", ""); return 1; }   /* with more below there is no room for it */
    }
    if (!i--) return ship_row(l, s, "All nine fly and shoot alike.");
    if (teams && !i--) return team_row(l, s);
    if (!i--) return say_row(s);
    if (l->way_in[0] && !i--) { row(s, OHB_SET_BUTTON, COPY, "Copy the address", SDL_strcmp(l->copied, l->way_in) ? "For those who are to come from the internet." : "It is copied. Give it to those who are to come from the internet."); return 1; }
    if (!i--) { row(s, OHB_SET_SPACE, NOTHING, "", ""); return 1; }
    if (!i--) { row(s, OHB_SET_SIGN, SETTINGS, "Settings", "The picture, the sound and the controls."); return 1; }
    if (!i--) { row(s, OHB_SET_SIGN, LEAVE, "Leave", g->hosts ? "And the game is over for all." : "Back to the title."); return 1; }
    return 0;
}
static int flight(const OhbLobby *l, int i, OhbSetting *s) {
    const OhbSession *g = &l->party->session;
    const int together = g->set.sides == OHB_TOGETHER;
    if (!i--) { row(s, OHB_SET_SIGN, FLY, "Fly on", "The others have not waited."); return 1; }
    if (!i--) return ship_row(l, s, "The others see another one at once.");
    if (g->set.sides == OHB_BY_TEAMS && !i--) return team_row(l, s);
    if (!i--) return say_row(s);
    if (!i--) { row(s, OHB_SET_SPACE, NOTHING, "", ""); return 1; }
    if (!i--) { row(s, OHB_SET_SIGN, SETTINGS, "Settings", "The picture, the sound and the controls."); return 1; }
    if (!i--) {
        row(s, OHB_SET_SIGN, ANOTHER, "Give this ship up", together ? "You begin again where the mission did. When nobody else flies, it has failed." : "You begin again somewhere else. It counts as lost.");
        if (g->me < 0 || !ohb_party_fights(l->party) || ohb_party_flight(l->party)->scene->battle.arms.hull <= 0) s->off = "It is lost already.";
        return 1;
    }
    if (g->hosts && !i--) { row(s, OHB_SET_SIGN, TO_ROOM, together ? "End this mission" : "End this fight", "All of you go back to where the next one is chosen."); return 1; }
    if (!i--) { row(s, OHB_SET_SIGN, LEAVE, "Leave", g->hosts ? "And the game is over for all." : "The others go on without you."); return 1; }
    return 0;
}
int ohb_lobby_row(OhbLobby *l, int page, int i, OhbSetting *s) {
    switch (page) {
    case OHB_LOBBY_HOME: return home(l, i, s);
    case OHB_LOBBY_HOST: return host(l, i, s);
    case OHB_LOBBY_JOIN: return join(l, i, s);
    case OHB_LOBBY_KNOCKS: if (i) return 0; row(s, OHB_SET_SIGN, CANCEL, "Cancel", "Back to the list."); return 1;
    case OHB_LOBBY_ROOM: return room(l, i, s);
    case OHB_LOBBY_FLIGHT: return flight(l, i, s);
    default: return 0;
    }
}

/* ---- beside them -------------------------------------------------------- */
static int line(OhbBeside *b, OhbBesideOf of, const char *text) { b->of = of, SDL_strlcpy(b->text, text, sizeof b->text); return 1; }
static int pilots(const OhbLobby *l, int i, OhbBeside *b, int and_news) {
    const OhbParty *p = l->party;
    const OhbSession *s = &p->session;
    const int teams = s->set.sides == OHB_BY_TEAMS;
    int n = 0;
    for (int k = 0; k < OHB_PILOTS; k++) n += s->seat[k].of != OHB_SEAT_FREE;
    if (!i--) { SDL_snprintf(b->end, sizeof b->end, "%d of 8", n); return line(b, OHB_BESIDE_HEADING, "Pilots"); }
    for (int k = 0; k < OHB_PILOTS; k++) {
        const OhbSeat *a = &s->seat[k];
        char ping[24] = "";
        if (a->of == OHB_SEAT_FREE || i--) continue;
        const int ms = k == s->me && !s->hosts ? 1 + (int)(s->line[0].ping / 1000) : a->ping;
        if (a->of == OHB_SEAT_BOT) SDL_strlcpy(ping, "  bot", sizeof ping); else if (!ms) SDL_strlcpy(ping, "  host", sizeof ping); else if (ms > 0) SDL_snprintf(ping, sizeof ping, "  %d ms", ms);
        SDL_snprintf(b->end, sizeof b->end, "%s%s", ohb_ship_name(a->looks), ping);
        b->mark = teams ? ohb_team_color(a->team) : 0;
        SDL_snprintf(b->text, sizeof b->text, k == s->me ? "%s (you)" : "%s", a->name), b->of = OHB_BESIDE_TEXT;
        return 1;
    }
    if (!i--) { b->of = OHB_BESIDE_ROOM; return 1; }
    if (and_news && i < p->lines) return line(b, p->line[i].of == OHB_LINE_SAID ? OHB_BESIDE_SAID : OHB_BESIDE_FAINT, p->line[i].text);
    return 0;
}
/* The game's own words about that mission. */
static int briefing(const OhbLobby *l, const char *level, int i, OhbBeside *b) {
    const int is = mission_of(l, level);
    if (is < 0) return 0;
    const OhbPlace *p = &l->campaign->place[l->campaign->level[is].place];
    if (!i) return line(b, OHB_BESIDE_HEADING, p->name);
    if (i > 1 || !p->briefing) return 0;
    b->whole = p->briefing;
    return line(b, OHB_BESIDE_SAID, "");
}
/* What is still to be done; the one that he is after is lit. */
static int to_do(const OhbLobby *l, int i, OhbBeside *b) {
    const OhbBattle *is = &ohb_party_flight(l->party)->scene->battle;
    int done = 0, all = 0;
    for (int k = 0; k < is->goals; k++) {
        const OhbGoal *g = &is->goal[k];
        if (g->aim == OHB_START || g->aim == OHB_SYNC || g->aim == OHB_LAST || g->aim == OHB_BEACON || (g->optional && g->done)) continue;
        all++, done += g->done;
        if (!g->done && i > 0 && !--i) { if (k == is->now) b->mark = OHB_EMBER_HOT; return line(b, k == is->now ? OHB_BESIDE_SAID : OHB_BESIDE_TEXT, g->text); }
    }
    if (i) return 0;
    SDL_snprintf(b->end, sizeof b->end, "%d of %d done", done, all);
    return line(b, OHB_BESIDE_HEADING, "To do");
}
/* How the others get here. */
static void look_for_mine(OhbLobby *l) {
    if (l->looked && SDL_GetTicks() - l->looked < 4000) return;
    for (l->mines = 0; l->mines < (int)SDL_arraysize(l->mine) && ohb_udp_mine(l->mines, l->mine[l->mines], sizeof *l->mine);) l->mines++;
    l->looked = SDL_GetTicks();
}
static int addresses(OhbLobby *l, int i, OhbBeside *b) {
    look_for_mine(l);
    if (!i--) return line(b, OHB_BESIDE_HEADING, "How they get here");
    if (!i--) return line(b, OHB_BESIDE_TEXT, "In the house they find it by themselves, under \"Join a game\". Anybody else types your address:");
    for (int k = 0; k < l->mines; k++) if (!i--) {
        const char *at = l->mine[k];
        char text[128];
        if (l->port == OHB_PORT) SDL_strlcpy(text, at, sizeof text); else SDL_snprintf(text, sizeof text, SDL_strchr(at, ':') ? "[%s]:%d" : "%s:%d", at, l->port);
        return line(b, OHB_BESIDE_SAID, text);
    }
    if (!i--) { b->of = OHB_BESIDE_ROOM; return 1; }
    if (i) return 0;
    if (l->internet) return line(b, OHB_BESIDE_FAINT, "Over the internet that is your router's address. It is asked for it, and for a way in, when you open the game.");
    SDL_snprintf(b->text, sizeof b->text, "Over the internet that is your router's address, and it has to pass UDP port %d on to this machine.", l->port), b->of = OHB_BESIDE_FAINT;
    return 1;
}
/* How it stands with the internet, for a line over his room. */
static void way_in(OhbLobby *l, char *out, size_t size) {
    out[0] = 0;
    if (!l->router) return;
    look_for_mine(l);
    if (l->router_says == OHB_ROUTER_ASKED) SDL_strlcpy(out, " Your router is being asked to let others in ...", size);
    else if (l->router_says == OHB_ROUTER_BEHIND) SDL_strlcpy(out, " Your router is behind another one, your provider's perhaps: nobody can come in from the internet.", size);
    else if (l->router_says == OHB_ROUTER_NO) SDL_snprintf(out, size, " Your router lets nobody in by itself: it has to be told to pass UDP port %d on to %s.", l->port, l->mines ? l->mine[0] : "this machine");
    else if (l->way_in[0]) SDL_snprintf(out, size, " From the internet: %s", l->way_in);
    else SDL_strlcpy(out, " Your router lets others in. It has not said by which address.", size);
}
/* His ship, as large as it is beside the others. */
static const OhbHologram *his(OhbLobby *l) {
    OhbHologram *h = &l->ship[l->looks];
    char name[16];
    if (h->facets) return h;
    SDL_snprintf(name, sizeof name, l->looks == 1 ? "SHIP.BIN" : "NETSHIP%d.BIN", l->looks);
    const float size = l->looks == 1 ? 4.0f : 1.0f;      /* 0x431158 */
    if (!ohb_hologram_load(h, l->party->game, name, size)) ohb_hologram_free(h), ohb_hologram_load(h, l->party->startup, name, size);
    return h;
}
static int ship(OhbLobby *l, int i, OhbBeside *b, float high) {
    const float size = his(l)->size;
    if (!i--) return line(b, OHB_BESIDE_HEADING, ohb_ship_name(l->looks));
    if (!i--) { b->of = OHB_BESIDE_DRAWN, b->high = high; return 1; }
    if (!i--) { SDL_snprintf(b->text, sizeof b->text, "What comes within %.1f units of its middle hits it.", size), b->of = OHB_BESIDE_TEXT; return 1; }
    if (l->looks == OHB_LOOKS && !i--) return line(b, OHB_BESIDE_FAINT, "It was in the game's files in 1996, but nobody could choose it.");
    return 0;
}
void ohb_lobby_draws(OhbLobby *l, const OhbCanvas *c, OhbBox b, double seconds) {
    const float side = b.w < b.h * 1.5f ? b.w / 1.5f : b.h;
    ohb_hologram_draw(his(l), c, b, side / 7.0f, 0.7f + (float)SDL_fmod(seconds * 0.6, 6.283185307), 0.42f, OHB_PHOSPHOR);
}
/* Who is there, and what they say, and what they are to do together; or while he chooses his ship, that. */
static int pilots_and_more(OhbLobby *l, int page, int on, int i, OhbBeside *b) {
    OhbBeside none;
    const OhbSession *s = &l->party->session;
    int n = 0;
    if (!l->party->on) return 0;
    const int ships = on == SHIP, together = s->set.sides == OHB_TOGETHER;
    if (pilots(l, i, b, !ships)) return 1;
    while (pilots(l, n, &none, !ships)) n++;
    if (ships) return ship(l, i - n, b, 150);
    if (!together) return 0;
    if (l->party->lines && i == n++) { b->of = OHB_BESIDE_ROOM; return 1; }
    return page == OHB_LOBBY_FLIGHT && ohb_party_fights(l->party) ? to_do(l, i - n, b) : briefing(l, s->set.level, i - n, b);
}
int ohb_lobby_beside(OhbLobby *l, int page, int on, int i, OhbBeside *b) {
    switch (page) {
    case OHB_LOBBY_HOME: return ship(l, i, b, 230);
    case OHB_LOBBY_HOST:
        if (l->sides == OHB_TOGETHER && (on == ARENA || on == SIDES || on == DIFFICULTY)) return briefing(l, l->campaign->level[l->mission].level, i, b);
        return addresses(l, i, b);
    case OHB_LOBBY_ROOM: case OHB_LOBBY_FLIGHT: return pilots_and_more(l, page, on, i, b);
    default: return 0;
    }
}
const char *ohb_lobby_title(OhbLobby *l, int page, const char **under, int *alarm) {
    static char text[320];
    char way[160];
    const OhbParty *p = l->party;
    const OhbSession *s = &p->session;
    switch (page) {
    case OHB_LOBBY_HOME:
        *under = p->why[0] ? p->why : "Up to eight, against each other or together, in the house or over the internet.", *alarm = p->why[0] != 0;
        return "Multiplayer";
    case OHB_LOBBY_HOST: if (p->why[0]) *under = p->why, *alarm = 1; return "Host a game";
    case OHB_LOBBY_JOIN:
        *under = p->why[0] ? p->why : p->founds ? "These are in the house:" : "Looking for games in the house ...", *alarm = p->why[0] != 0;
        return "Join a game";
    case OHB_LOBBY_KNOCKS:
        *under = p->finder ? "Looking for that address ..." : "Knocking at the door ...";
        if (p->finder || s->phase == OHB_KNOCKS) return "Joining a game";
        SDL_snprintf(text, sizeof text, "%s is being loaded ...", ohb_lobby_place(l, s->set.level)), *under = text;
        return s->set.name;
    case OHB_LOBBY_ROOM: case OHB_LOBBY_FLIGHT:
        way_in(l, way, sizeof way);
        const int together = s->set.sides == OHB_TOGETHER;
        SDL_snprintf(text, sizeof text, "%s, %s.%s%s", ohb_lobby_place(l, s->set.level), s->set.sides == OHB_BY_TEAMS ? "team against team" : together ? "together" : "each against all",
                     page == OHB_LOBBY_FLIGHT ? together ? " It goes on meanwhile." : " The fight goes on." : s->hosts ? "" : together ? " The host begins it." : " The host begins the fight.", way);
        *under = text;
        if (page == OHB_LOBBY_ROOM && p->why[0]) *under = p->why, *alarm = 1;
        return s->set.name;
    default: return "";
    }
}

/* ---- what he does ------------------------------------------------------- */
/* As many bots as he wants, and as the seats that are left. */
static void bots(OhbLobby *l) {
    OhbSession *s = &l->party->session;
    const int wanted = l->bots;
    int there = 0;
    for (int i = OHB_PILOTS - 1; i >= 0; i--) if (s->seat[i].of == OHB_SEAT_BOT) {
        if (s->seat[i].skill != l->skill || there == wanted) ohb_session_clear(s, i);
        else there++;
    }
    while (there < wanted) {
        int who = 0;
        for (int i = 0; i < OHB_PILOTS && who < OHB_PILOTS - 1; i++) if (s->seat[i].of == OHB_SEAT_BOT && !SDL_strcmp(s->seat[i].name, k_bot[who])) who++, i = -1;
        if (who == OHB_PILOTS - 1 || ohb_session_bot(s, k_bot[who], 1 + (l->looks + who) % 8, l->sides == OHB_BY_TEAMS ? -1 : 0, l->skill) < 0) return;
        there++;
    }
}
static int his_house(const OhbLobby *l) { const OhbParty *p = l->party; return p->on && !p->finder && p->session.hosts && p->session.phase != OHB_GONE; }
static void tell_set_up(OhbLobby *l) {
    OhbSession *s = &l->party->session;
    if (!his_house(l)) return;
    OhbSetUp now = set_up(l);
    SDL_strlcpy(now.name, s->set.name, sizeof now.name);   /* that stays as it was when they found it */
    ohb_session_set(s, &now), bots(l);
}
/* A mission that they have flown together is over, and all have seen how it went. */
static void next_mission(OhbLobby *l) {
    OhbSession *s = &l->party->session;
    if (!ohb_party_fights(l->party) || s->truth.several.rules.sides != OHB_TOGETHER || s->truth.several.over < OHB_LOBBY_NEXT * 65536) return;
    const char *next = ohb_lobby_next(l, s->set.level, !s->truth.scene->battle.failed);
    l->mission = next ? mission_of(l, next) : 0;
    if (!next) ohb_session_stop(s), tell_set_up(l);      /* that was the last one: they meet again, and may begin with the first */
    else if (!ohb_session_goes_on(s, next)) SDL_strlcpy(l->party->why, "The next mission is not in your game files.", sizeof l->party->why);
}
void ohb_lobby_tends(OhbLobby *l) {
    const int house = his_house(l), internet = house && l->internet && !l->party->time;
    if (house) bots(l), next_mission(l);
    if (internet && !l->router) l->router = ohb_router_ask(l->port);
    if (!internet && l->router) ohb_router_leave(l->router), l->router = NULL;
    if (l->router) l->router_says = ohb_router_says(l->router, l->way_in, sizeof l->way_in); else l->way_in[0] = 0;
}
static void tell_him(OhbLobby *l, int team_now) {
    l->party->me = him(l), l->party->me.team = (uint8_t)team_now;
    if (l->party->on && !l->party->finder) ohb_session_me(&l->party->session, &l->party->me);
}
void ohb_lobby_opens(OhbLobby *l) {
    const OhbSetUp set = set_up(l);
    l->party->me = him(l);
    if (ohb_party_host(l->party, &set, l->port)) bots(l);   /* else why is over the rows */
}
void ohb_lobby_goes(OhbLobby *l, const char *where) { l->party->me = him(l), ohb_party_join(l->party, where); }

void ohb_lobby_set(OhbLobby *l, int id, int v) {
    OhbParty *p = l->party;
    l->where = OHB_STAY;
    if (id >= FOUND && id < FOUND + p->founds) { ohb_lobby_goes(l, p->found[id - FOUND].where); return; }
    switch (id) {
    case SHIP: l->looks = SDL_clamp(v, 0, OHB_LOOKS - 1) + 1, tell_him(l, team(l)); break;
    case TEAM: tell_him(l, SDL_clamp(v, 0, OHB_TEAMS - 1)); break;
    case ARENA:
        if (l->sides == OHB_TOGETHER) l->mission = SDL_clamp(v, 0, OHB_LEVELS - 1); else SDL_strlcpy(l->level, k_arena[SDL_clamp(v, 0, ARENAS - 1)], sizeof l->level);
        tell_set_up(l);
        break;
    case SIDES: l->sides = SDL_clamp(v, OHB_EACH, OHB_TOGETHER), tell_set_up(l); break;
    case DIFFICULTY: l->difficulty = SDL_clamp(v, 0, 3), tell_set_up(l); break;
    case KILLS: l->kills = k_kills[SDL_clamp(v, 0, COUNTS - 1)], tell_set_up(l); break;
    case MINUTES: l->minutes = k_minutes[SDL_clamp(v, 0, COUNTS - 1)], tell_set_up(l); break;
    case BOTS: l->bots = SDL_clamp(v, 0, OHB_PILOTS - 1), tell_set_up(l); break;
    case SKILL: l->skill = SDL_clamp(v, 0, 3), tell_set_up(l); break;
    case INTERNET: l->internet = v != 0; break;
    case COPY: if (SDL_SetClipboardText(l->way_in)) SDL_strlcpy(l->copied, l->way_in, sizeof l->copied); break;
    case HOST: p->why[0] = 0, l->where = OHB_LOBBY_HOST; break;
    case JOIN: p->why[0] = 0, l->where = OHB_LOBBY_JOIN; break;
    case OPEN: ohb_lobby_opens(l); break;
    case GO: ohb_lobby_goes(l, l->address); break;
    case CANCEL: ohb_party_leave(p); break;
    case BEGIN: p->why[0] = 0; if (!ohb_session_start(&p->session)) SDL_strlcpy(p->why, "This level is not in your game files.", sizeof p->why); break;
    case TO_ROOM: ohb_session_stop(&p->session); break;
    case SETTINGS: l->where = OHB_GO_SETTINGS; break;
    case FLY: l->where = OHB_GO_FLY; break;
    case ANOTHER: l->gives_up = 1, l->where = OHB_GO_FLY; break;
    case OHB_OWN_BACK: if (p->finder || p->session.phase == OHB_KNOCKS || p->session.phase == OHB_LOADS) { ohb_party_leave(p); break; }
        /* fall through */
    case LEAVE: l->where = p->session.hosts ? OHB_GO_END : OHB_GO_PART; break;
    default: break;
    }
}
void ohb_lobby_typed(OhbLobby *l, int id, const char *text) {
    l->where = OHB_STAY;
    switch (id) {
    case NAME: if (text[0]) SDL_strlcpy(l->name, text, sizeof l->name), tell_him(l, team(l)); break;
    case GAME: SDL_strlcpy(l->game, text, sizeof l->game); break;
    case ADDRESS: SDL_strlcpy(l->address, text, sizeof l->address); break;
    case SAY: if (l->party->on) ohb_session_says(&l->party->session, text); break;
    default: break;
    }
}
