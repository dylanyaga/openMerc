/*************************************************************************

   This file is part of 'Mercenaries of Astonia v2'
   Copyright (c) 1997-2001 Daniel Brockhaus (joker@astonia.com)
   All rights reserved.

   openMerc, the 2026 modernization: Dylan Yaga.
   If you use this version, please credit both: "based on the Mercenaries
   of Astonia engine by Daniel Brockhaus, modernized as openMerc by Dylan Yaga".
   Non-commercial use only, as the original licence asks.

 **************************************************************************/

/*
 * The admin app's editors: what acct.cgi did, through the
 * server. Every record is edited field by field from the field tables
 * (record_fields.h), so every field is there; the old editor's labels come
 * from admin_labels.h.
 *
 *   GET    /admin/api/schema/<kind>           the fields, with labels and flag bits
 *   GET    /admin/api/<kind>?filter=&q=&offset=&limit=   a list
 *   GET    /admin/api/<kind>/<id>             one record
 *   PUT    /admin/api/<kind>/<id>             {"fields": {name: value, ...}} (only what changes)
 *   POST   /admin/api/<template kind>/<id>/copy   into the first free number
 *   DELETE /admin/api/<template kind>/<id>    used = 0 (a respawning character
 *                                             template is reset, as acct.cgi did)
 *   GET    /admin/api/players/<id>/moa        the player's login file
 *   GET    /admin/api/item-drivers            which item templates use which driver
 *   GET    /admin/api/audit                   the audit log (admin)
 *
 * Kinds and roles: char-templates and item-templates (builder), players
 * (moderator), items (builder or moderator, read only, as in acct.cgi);
 * admin may do everything. The world is only touched on the game thread
 * (app().web.in_game); every change goes to the audit log with the changed
 * fields before and after. Strings are the game's single bytes (Latin-1 in
 * JSON); writing one keeps the bytes after its NUL, as strcpy did.
 */
#include "httplib.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "web/json.h"
#include "storage/db/record_db.h"
#include "storage/db/record_fields.h"
#include "web/admin/admin_labels.h"
#include "web/admin/admin_web.h"
#include "web/web_internal.h"
#include "app/app.h"
#include "core/server.h"
#include "storage/storage.h"
#include "app/game_log.h"

namespace {

struct EditKind {
    const char *path, *roles;
    bool writable, templates, player_labels;
    const Field *fields;
    size_t nfields, size;
    int count;
    unsigned char *(*base)(void);
};

unsigned char *chars_base(void)
{
    return (unsigned char *)game().world.chars.data();
}
unsigned char *items_base(void)
{
    return (unsigned char *)game().world.items.data();
}
unsigned char *ctemp_base(void)
{
    return (unsigned char *)game().world.char_templates.data();
}
unsigned char *itemp_base(void)
{
    return (unsigned char *)game().world.item_templates.data();
}

const EditKind kinds[] = {
        {"char-templates", "builder", true, true, false, character_fields, character_field_count,
         sizeof(struct character), MAXTCHARS, ctemp_base},
        {"item-templates", "builder", true, true, false, item_record_fields, item_record_field_count,
         sizeof(struct item), MAXTITEM, itemp_base},
        {"players", "moderator", true, false, true, character_fields, character_field_count, sizeof(struct character),
         MAXCHARS, chars_base},
        {"items", "builder moderator", false, false, false, item_record_fields, item_record_field_count,
         sizeof(struct item), MAXITEM, items_base},
};

const EditKind *kind_of(const std::string &path)
{
    for (const EditKind &k : kinds) {
        if (path == k.path) {
            return &k;
        }
    }
    return nullptr;
}

bool is_char(const EditKind &k)
{
    return k.fields == character_fields;
}

/* does record <id> of <k> exist for the editor (as acct.cgi's lists had them)? */
bool exists(const EditKind &k, int id)
{
    if (id < 0 || id >= k.count || (id == 0 && strcmp(k.path, "char-templates"))) {
        return false;
    }
    if (is_char(k)) {
        const struct character &c = ((const struct character *)k.base())[id];

        return c.used != USE_EMPTY && (k.templates || (c.flags & CF_PLAYER));
    }
    const struct item &x = ((const struct item *)k.base())[id];

    if (x.used == USE_EMPTY) {
        return false;
    }
    return k.templates || (!(x.x == 0 && x.y == 0 && x.carried == 0) && !(x.flags & IF_SPELL));
}

/* ---- values ---- */

std::string text_of(const unsigned char *p, size_t size)
{
    return json_quote(std::string((const char *)p, strnlen((const char *)p, size)));
}

std::string field_json(const unsigned char *rec, const Field &f)
{
    const unsigned char *p = rec + f.offset;
    size_t es = elem_size(f.elem), count = f.size / es;
    std::string out;

    switch (f.kind) {
    case Kind::num:
        return std::to_string(get_elem(p, f.elem));
    case Kind::str:
        return text_of(p, f.size);
    case Kind::raw:
        if (f.row_bytes && f.row_bytes < f.size) {
            for (size_t r = 0; r < f.size / f.row_bytes; r++) {
                out += (r ? "," : "") + text_of(p + r * f.row_bytes, f.row_bytes);
            }
            return "[" + out + "]";
        }
        return text_of(p, f.size);
    case Kind::arr: {
        size_t per = f.row_bytes ? f.row_bytes / es : count;

        for (size_t i = 0; i < count; i++) {
            if (per < count && i % per == 0) {
                out += i ? ",[" : "[";
            } else if (i) {
                out += ",";
            }
            out += std::to_string(get_elem(p + i * es, f.elem));
            if (per < count && (i + 1) % per == 0) {
                out += "]";
            }
        }
        return "[" + out + "]";
    }
    }
    return "null";
}

std::string record_json(const EditKind &k, int id)
{
    const unsigned char *rec = k.base() + (size_t)id * k.size;
    std::string out = "{\"id\":" + std::to_string(id) + ",\"fields\":{";

    for (size_t i = 0; i < k.nfields; i++) {
        out += (i ? ",\"" : "\"") + std::string(k.fields[i].column) + "\":" + field_json(rec, k.fields[i]);
    }
    return out + "}}";
}

bool in_range(double v, Elem e)
{
    static const double lim = 9007199254740992.0; /* 2^53: what a JSON number holds exactly */
    double lo = 0, hi = 0;

    switch (e) {
    case Elem::u8:
        hi = 255;
        break;
    case Elem::i8:
        lo = -128;
        hi = 127;
        break;
    case Elem::u16:
        hi = 65535;
        break;
    case Elem::i16:
        lo = -32768;
        hi = 32767;
        break;
    case Elem::u32:
        hi = 4294967295.0;
        break;
    case Elem::i32:
        lo = -2147483648.0;
        hi = 2147483647.0;
        break;
    case Elem::u64:
        hi = lim;
        break;
    case Elem::i64:
        lo = -lim;
        hi = lim;
        break;
    }
    return std::floor(v) == v && v >= lo && v <= hi;
}

void flatten(const Json &v, std::vector<const Json *> &out)
{
    if (v.type == Json::Type::array) {
        for (const Json &e : v.array) {
            flatten(e, out);
        }
    } else {
        out.push_back(&v);
    }
}

/* writes <text> and its NUL at <p> (size bytes), keeping what follows */
bool put_text(const Json &v, unsigned char *p, size_t size, const std::string &key, std::string &err)
{
    std::string bytes;

    if (v.type != Json::Type::string || !json_to_latin1(v.string, bytes)) {
        err = key + ": expected a string (Latin-1 letters only)";
        return false;
    }
    if (bytes.size() >= size) {
        err = key + ": at most " + std::to_string(size - 1) + " characters";
        return false;
    }
    memcpy(p, bytes.data(), bytes.size());
    p[bytes.size()] = 0;
    return true;
}

/* <fields> onto a copy of the record: checks everything first; before /
   after = the changed fields, as JSON objects */
/* kindred bits of which a character has at most one (the editor shows
   each group as radio buttons with "none"; purple, monster etc. are free) */
struct BitGroup {
    const char *name;
    unsigned int mask;
};

const BitGroup kindred_groups[] = {
        {"Gender", KIN_MALE | KIN_FEMALE},
        {"Race", KIN_MERCENARY | KIN_SEYAN_DU | KIN_TEMPLAR | KIN_ARCHTEMPLAR | KIN_HARAKIM | KIN_ARCHHARAKIM |
                         KIN_WARRIOR | KIN_SORCERER},
};

bool apply(const EditKind &k, int id, const Json &fields, std::string &err, std::string &before, std::string &after)
{
    unsigned char *live = k.base() + (size_t)id * k.size;
    std::vector<unsigned char> rec(live, live + k.size);

    if (fields.type != Json::Type::object) {
        err = "expected {\"fields\": {name: value, ...}}";
        return false;
    }
    for (const auto &kv : fields.object) {
        const Field *f = nullptr;

        for (size_t i = 0; i < k.nfields && !f; i++) {
            if (kv.first == k.fields[i].column) {
                f = &k.fields[i];
            }
        }
        if (!f) {
            err = "unknown field " + kv.first;
            return false;
        }
        unsigned char *p = rec.data() + f->offset;
        size_t es = elem_size(f->elem), count = f->size / es;

        switch (f->kind) {
        case Kind::num:
            if (kv.second.type != Json::Type::number || !in_range(kv.second.number, f->elem)) {
                err = kv.first + ": a whole number in its range is needed";
                return false;
            }
            put_elem(p, f->elem, (int64_t)kv.second.number);
            break;
        case Kind::arr: {
            std::vector<const Json *> all;

            flatten(kv.second, all);
            if (kv.second.type != Json::Type::array || all.size() != count) {
                err = kv.first + ": " + std::to_string(count) + " numbers are needed";
                return false;
            }
            for (size_t i = 0; i < count; i++) {
                if (all[i]->type != Json::Type::number || !in_range(all[i]->number, f->elem)) {
                    err = kv.first + "[" + std::to_string(i) + "]: a whole number in its range is needed";
                    return false;
                }
                put_elem(p + i * es, f->elem, (int64_t)all[i]->number);
            }
            break;
        }
        case Kind::str:
            if (!put_text(kv.second, p, f->size, kv.first, err)) {
                return false;
            }
            break;
        case Kind::raw:
            if (f->row_bytes && f->row_bytes < f->size) {
                size_t rows = f->size / f->row_bytes;

                if (kv.second.type != Json::Type::array || kv.second.array.size() != rows) {
                    err = kv.first + ": " + std::to_string(rows) + " strings are needed";
                    return false;
                }
                /* a row written back unchanged keeps its bytes (its text and
				   NUL land where they were), so rows holding numbers survive */
                for (size_t r = 0; r < rows; r++) {
                    if (!put_text(kv.second.array[r], p + r * f->row_bytes, f->row_bytes,
                                  kv.first + "[" + std::to_string(r) + "]", err)) {
                        return false;
                    }
                }
            } else if (!put_text(kv.second, p, f->size, kv.first, err)) {
                return false;
            }
            break;
        }
    }
    if (is_char(k)) {
        unsigned int kin = ((const struct character *)rec.data())->kindred;

        for (const BitGroup &g : kindred_groups) {
            if (__builtin_popcount(kin & g.mask) > 1) {
                err = std::string("kindred: only one ") + g.name + " at a time";
                return false;
            }
        }
    }
    before = after = "{";
    for (size_t i = 0; i < k.nfields; i++) {
        const Field &f = k.fields[i];

        if (memcmp(live + f.offset, rec.data() + f.offset, f.size)) {
            std::string sep = before.size() > 1 ? "," : "";

            before += sep + "\"" + f.column + "\":" + field_json(live, f);
            after += sep + "\"" + f.column + "\":" + field_json(rec.data(), f);
        }
    }
    before += "}";
    after += "}";
    memcpy(live, rec.data(), k.size);
    return true;
}

/* ---- the schema ---- */

std::string strings(const char *const *s, size_t n)
{
    std::string out;

    for (size_t i = 0; i < n; i++) {
        out += (i ? "," : "") + json_quote(s[i] ? s[i] : "");
    }
    return "[" + out + "]";
}

std::string bits(const BitName *b)
{
    std::string out;

    for (; b->bit >= 0; b++) {
        out += (out.empty() ? "" : ",") + std::string("{\"bit\":") + std::to_string(b->bit) +
               ",\"name\":" + json_quote(b->name) + ",\"note\":" + json_quote(b->note) + "}";
    }
    return "[" + out + "]";
}

std::string skill_names(void)
{
    std::vector<const char *> n;

    for (int i = 0; i < MAXSKILL; i++) {
        n.push_back(skill_table[i].name);
    }
    return strings(n.data(), n.size());
}

std::string schema(const EditKind &k)
{
    static const char *const char_cols[] = {"Start value", "Race mod", "Race max", "Difficulty", "Dynamic", "Total"};
    static const char *const item_cols[] = {"Inactive mod", "Active mod", "Min to wear"};
    static const char *const states[] = {"Inactive", "Active"};
    bool ch = is_char(k);
    std::string out;

    for (size_t i = 0; i < k.nfields; i++) {
        const Field &f = k.fields[i];
        std::string name = f.column;
        size_t es = elem_size(f.elem);
        static const char *const kind_names[] = {"num", "arr", "str", "raw"};
        static const char *const types[] = {"u8", "i8", "u16", "i16", "u32", "i32", "u64", "i64"};
        std::string e = "{\"name\":" + json_quote(name) + ",\"kind\":\"" + kind_names[(int)f.kind] + "\",\"type\":\"" +
                        types[(int)f.elem] + "\",\"size\":" + std::to_string(f.size);

        if (f.kind == Kind::arr) {
            size_t count = f.size / es, per = f.row_bytes ? f.row_bytes / es : count;

            e += ",\"count\":" + std::to_string(count) + ",\"cols\":" + std::to_string(per);
        }
        if (f.kind == Kind::raw && f.row_bytes) {
            e += ",\"rows\":" + std::to_string(f.size / f.row_bytes) + ",\"row_size\":" + std::to_string(f.row_bytes);
        }
        /* labels */
        if (name == "attrib") {
            e += ",\"row_labels\":" + strings(label_attrib, MAXATTRIB) +
                 ",\"col_labels\":" + (ch ? strings(char_cols, 6) : strings(item_cols, 3));
        } else if (name == "skill") {
            e += ",\"row_labels\":" + skill_names() +
                 ",\"col_labels\":" + (ch ? strings(char_cols, 6) : strings(item_cols, 3));
        } else if (name == "hp" || name == "endurance" || name == "mana") {
            e += ",\"labels\":" + (ch ? strings(char_cols, 6) : strings(item_cols, 3));
        } else if (ch && name == "data") {
            e += ",\"labels\":" + strings(k.player_labels ? label_player_data : label_npc_data, 100);
        } else if (ch && name == "text_slots") {
            e += ",\"labels\":" + strings(k.player_labels ? label_player_text : label_npc_text, MAXCHTEXT);
        } else if (ch && name == "worn") {
            e += ",\"labels\":" + strings(label_worn, MAXWORN);
        } else if (!ch && f.kind == Kind::arr && f.size / es == 2) {
            e += ",\"labels\":" + strings(states, 2);
        }
        if (name == "flags") {
            e += ",\"bits\":" + bits(ch ? bits_char_flags : bits_item_flags);
        } else if (name == "kindred") {
            e += ",\"bits\":" + bits(bits_kindred) + ",\"groups\":[";
            for (const BitGroup &g : kindred_groups) {
                std::string list;

                for (int b = 0; b < 32; b++) {
                    if (g.mask & (1u << b)) {
                        list += (list.empty() ? "" : ",") + std::to_string(b);
                    }
                }
                e += std::string(&g == kindred_groups ? "" : ",") + "{\"name\":" + json_quote(g.name) + ",\"bits\":[" +
                     list + "]}";
            }
            e += "]";
        }
        out += (out.empty() ? "" : ",") + e + "}";
    }
    return "{\"kind\":\"" + std::string(k.path) + "\",\"writable\":" + (k.writable ? "true" : "false") +
           ",\"templates\":" + (k.templates ? "true" : "false") + ",\"fields\":[" + out + "]}";
}

/* ---- lists ---- */

bool is_monster_sprite(int sprite)
{
    return sprite == 12240 || sprite == 18384 || sprite == 21456; /* Grolms, Gargoyles, Ice Gargoyles */
}

/* acct.cgi's character template lists */
bool char_filter(const struct character &c, int id, const std::string &filter)
{
    if (filter == "all") {
        return true;
    }
    if (filter == "monsters") {
        return is_monster_sprite(c.sprite);
    }
    if (filter == "nonmonster") {
        return !(c.kindred & KIN_MONSTER);
    }
    if (filter == "new") {
        return id >= 1012;
    }
    if (filter == "named") {
        if (is_monster_sprite(c.sprite) || c.sprite == 14288 || c.sprite == 31696) {
            return false;
        }
        for (const char *g : label_generic_names) {
            if (strcmp(c.name, g) == 0) {
                return false;
            }
        }
        return true;
    }
    if (is_monster_sprite(c.sprite)) /* the default list, and "good" */
    {
        return false;
    }
    return filter != "good" || c.alignment >= 0;
}

bool matches(const char *name, size_t size, int id, const std::string &q)
{
    if (q.empty()) {
        return true;
    }
    if (isdigit((unsigned char)q[0])) {
        return atoi(q.c_str()) == id;
    }
    std::string n(name, strnlen(name, size));

    return std::search(n.begin(), n.end(), q.begin(), q.end(), [](char a, char b) {
               return tolower((unsigned char)a) == tolower((unsigned char)b);
           }) != n.end();
}

ApiReply list(const EditKind &k, const std::string &filter, const std::string &q, int offset, int limit)
{
    std::string rows;
    int total = 0;

    for (int id = 0; id < k.count; id++) {
        if (!exists(k, id)) {
            continue;
        }
        std::string row;

        if (is_char(k)) {
            const struct character &c = ((const struct character *)k.base())[id];

            if ((k.templates && !char_filter(c, id, filter)) || !matches(c.name, sizeof(c.name), id, q)) {
                continue;
            }
            row = "{\"id\":" + std::to_string(id) +
                  ",\"name\":" + text_of((const unsigned char *)c.name, sizeof(c.name)) +
                  ",\"respawn\":" + ((c.flags & CF_RESPAWN) ? "true" : "false") + ",\"x\":" + std::to_string(c.x) +
                  ",\"y\":" + std::to_string(c.y) + ",\"exp_k\":" + std::to_string(c.points_tot >> 10) +
                  ",\"alignment\":" + std::to_string(c.alignment) +
                  ",\"online\":" + (c.used == USE_ACTIVE && (c.flags & CF_PLAYER) ? "true" : "false") + "}";
        } else {
            const struct item &x = ((const struct item *)k.base())[id];

            if (!matches(x.name, sizeof(x.name), id, q) ||
                (filter.rfind("driver:", 0) == 0 && x.driver != atoi(filter.c_str() + 7))) {
                continue;
            }
            row = "{\"id\":" + std::to_string(id) +
                  ",\"name\":" + text_of((const unsigned char *)x.name, sizeof(x.name)) +
                  ",\"value\":" + std::to_string(x.value) + ",\"driver\":" + std::to_string(x.driver) + ",\"data\":[";
            for (int d = 0; d < 5; d++) {
                row += (d ? "," : "") + std::to_string(x.data[d]);
            }
            row += "],\"x\":" + std::to_string(x.x) + ",\"y\":" + std::to_string(x.y) +
                   ",\"carried\":" + std::to_string(x.carried) + "}";
        }
        if (total >= offset && total < offset + limit) {
            rows += (rows.empty() ? "" : ",") + row;
        }
        total++;
    }
    return ApiReply{200, "{\"total\":" + std::to_string(total) + ",\"offset\":" + std::to_string(offset) +
                                 ",\"rows\":[" + rows + "]}"};
}

ApiReply item_drivers(void)
{
    std::map<int, std::string> templates; /* by driver: the templates using it */
    std::map<int, int> items;             /* by driver: how many items in the world */

    for (int n = 1; n < MAXTITEM; n++) {
        const struct item &x = ItemTemplate(n).rec();

        if (x.used != USE_EMPTY && x.driver) {
            std::string &s = templates[x.driver];

            s += (s.empty() ? "" : ",") + std::string("{\"id\":") + std::to_string(n) +
                 ",\"name\":" + text_of((const unsigned char *)x.name, sizeof(x.name)) + "}";
        }
    }
    for (int n = 1; n < MAXITEM; n++) {
        Item it(n);
        if (it.used() && it->driver) {
            items[it->driver]++;
        }
    }

    /* every named driver but IDR_NONE, and any other number in use */
    std::map<int, const DriverInfo *> all;
    for (int i = 0; i < driver_info_count; i++) {
        if (driver_info[i].driver) {
            all[driver_info[i].driver] = &driver_info[i];
        }
    }
    for (auto &kv : templates) {
        all.emplace(kv.first, nullptr);
    }
    for (auto &kv : items) {
        all.emplace(kv.first, nullptr);
    }

    std::string out;
    for (auto &kv : all) {
        const DriverInfo *d = kv.second;
        std::string slots;

        for (int i = 0; d && i < d->slot_count; i++) {
            slots += (i ? "," : "") + std::string("{\"slot\":") + std::to_string(d->slots[i].slot) +
                     ",\"name\":" + json_quote(d->slots[i].name) + ",\"note\":" + json_quote(d->slots[i].note) + "}";
        }
        out += (out.empty() ? "" : ",") + std::string("{\"driver\":") + std::to_string(kv.first) +
               ",\"name\":" + json_quote(d ? d->name : "") + ",\"note\":" + json_quote(d ? d->note : "") +
               ",\"slots\":[" + slots + "],\"templates\":[" + templates[kv.first] +
               "],\"items\":" + std::to_string(items[kv.first]) + "}";
    }
    std::string general;
    for (int i = 0; i < driver_general_slot_count; i++) {
        const GeneralSlot &g = driver_general_slots[i];

        general += (i ? "," : "") + std::string("{\"slot\":") + std::to_string(g.slot) +
                   ",\"name\":" + json_quote(g.name) + ",\"note\":" + json_quote(g.note) +
                   ",\"applies\":" + json_quote(g.applies) + "}";
    }
    return ApiReply{200, "{\"drivers\":[" + out + "],\"general\":[" + general + "]}"};
}

/* ---- HTTP ---- */

struct Change {
    std::string action, target, before, after;
};

int clamp(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

int param(const httplib::Request &req, const char *key, int def)
{
    return req.has_param(key) ? atoi(req.get_param_value(key).c_str()) : def;
}

std::string name_of(const EditKind &k, int id)
{
    const unsigned char *rec = k.base() + (size_t)id * k.size;
    const char *name = is_char(k) ? ((const struct character *)rec)->name : ((const struct item *)rec)->name;

    return std::string(name, strnlen(name, 40));
}

/* runs <fn> on the game thread; on success with a change, audits it */
void run(httplib::Response &res, const AdminSession &who, std::function<ApiReply(Change &)> fn)
{
    auto change = std::make_shared<Change>();
    ApiReply r;

    app().web.in_game(
            [fn, change] {
                ApiReply a = fn(*change);

                if (a.status == 200 && !change->action.empty()) {
                    storage().save_soon(); /* in world.db within a second */
                }
                return a;
            },
            r);
    if (r.status == 200 && !change->action.empty()) {
        app().web.admin.audit(who.name, change->action, change->target, change->before, change->after);
        xlog("Admin: %s: %s %s", who.name.c_str(), change->action.c_str(), change->target.c_str());
    }
    WebServer::json(res, r.status, r.json);
}

void route_schema(const httplib::Request &req, httplib::Response &res)
{
    const EditKind *k = kind_of(req.matches[1]);
    AdminSession who;

    if (!k) {
        WebServer::json(res, 404, "{\"error\":\"no such kind\"}");
        return;
    }
    if (app().web.admin.check(req, res, k->roles, false, who)) {
        ApiReply r;

        app().web.in_game([k] { return ApiReply{200, schema(*k)}; }, r); /* skill_table is the game's */
        WebServer::json(res, r.status, r.json);
    }
}

void route_list(const httplib::Request &req, httplib::Response &res)
{
    const EditKind *k = kind_of(req.matches[1]);
    AdminSession who;

    if (!app().web.admin.check(req, res, k->roles, false, who)) {
        return;
    }
    std::string filter = req.get_param_value("filter"), q = req.get_param_value("q");
    int offset = clamp(param(req, "offset", 0), 0, 1 << 30), limit = clamp(param(req, "limit", 500), 1, 5000);

    run(res, who, [k, filter, q, offset, limit](Change &) { return list(*k, filter, q, offset, limit); });
}

void route_get(const httplib::Request &req, httplib::Response &res)
{
    const EditKind *k = kind_of(req.matches[1]);
    int id = atoi(req.matches[2].str().c_str());
    AdminSession who;

    if (app().web.admin.check(req, res, k->roles, false, who)) {
        run(res, who, [k, id](Change &) {
            return exists(*k, id) ? ApiReply{200, record_json(*k, id)}
                                  : ApiReply{404, "{\"error\":\"no such record\"}"};
        });
    }
}

void route_put(const httplib::Request &req, httplib::Response &res)
{
    const EditKind *k = kind_of(req.matches[1]);
    int id = atoi(req.matches[2].str().c_str());
    AdminSession who;
    Json body;
    std::string err;

    if (!app().web.admin.check(req, res, k->roles, true, who)) {
        return;
    }
    if (!k->writable) {
        WebServer::json(res, 405, "{\"error\":\"these are read only\"}");
        return;
    }
    if (!json_parse(req.body, body, err) || !body.get("fields")) {
        WebServer::json(res, 400, "{\"error\":" + json_quote(err.empty() ? "expected {\"fields\": {...}}" : err) + "}");
        return;
    }
    Json fields = *body.get("fields");
    run(res, who, [k, id, fields](Change &c) {
        std::string e;

        if (!exists(*k, id)) {
            return ApiReply{404, "{\"error\":\"no such record\"}"};
        }
        if (!apply(*k, id, fields, e, c.before, c.after)) {
            return ApiReply{400, "{\"error\":" + json_quote(e) + "}"};
        }
        if (c.before != "{}") {
            c.action = "update";
            c.target = std::string(k->path) + "/" + std::to_string(id) + " (" + name_of(*k, id) + ")";
            if (!k->templates) {
                Character(id).update(); /* a player online sees the change */
            }
        }
        return ApiReply{200, record_json(*k, id)};
    });
}

void route_copy(const httplib::Request &req, httplib::Response &res)
{
    const EditKind *k = kind_of(req.matches[1]);
    int id = atoi(req.matches[2].str().c_str());
    AdminSession who;

    if (!app().web.admin.check(req, res, k->roles, true, who)) {
        return;
    }
    run(res, who, [k, id](Change &c) {
        if (!exists(*k, id)) {
            return ApiReply{404, "{\"error\":\"no such record\"}"};
        }
        int n;
        for (n = 1; n < k->count; n++) {
            if (((const unsigned char *)k->base())[(size_t)n * k->size] == USE_EMPTY) {
                break;
            }
        }
        if (n == k->count) {
            return ApiReply{409, "{\"error\":\"no free number left\"}"};
        }
        memcpy(k->base() + (size_t)n * k->size, k->base() + (size_t)id * k->size, k->size);
        c.action = "copy";
        c.target = std::string(k->path) + "/" + std::to_string(id) + " -> " + std::to_string(n) + " (" +
                   name_of(*k, n) + ")";
        return ApiReply{200, record_json(*k, n)};
    });
}

void route_delete(const httplib::Request &req, httplib::Response &res)
{
    const EditKind *k = kind_of(req.matches[1]);
    int id = atoi(req.matches[2].str().c_str());
    AdminSession who;

    if (!app().web.admin.check(req, res, k->roles, true, who)) {
        return;
    }
    run(res, who, [k, id](Change &c) {
        if (!exists(*k, id)) {
            return ApiReply{404, "{\"error\":\"no such record\"}"};
        }
        c.action = "delete";
        c.target = std::string(k->path) + "/" + std::to_string(id) + " (" + name_of(*k, id) + ")";
        c.before = record_json(*k, id);
        k->base()[(size_t)id * k->size] = USE_EMPTY;
        if (is_char(*k) && (CharTemplate(id)->flags & CF_RESPAWN)) {
            globals()->reset_char = id; /* as acct.cgi did */
        }
        return ApiReply{200, "{\"ok\":true}"};
    });
}

void route_moa(const httplib::Request &req, httplib::Response &res)
{
    int id = atoi(req.matches[1].str().c_str());
    AdminSession who;
    auto file = std::make_shared<std::string>();
    ApiReply r;

    if (!app().web.admin.check(req, res, "moderator", false, who)) {
        return;
    }
    app().web.in_game(
            [id, file] {
                const EditKind &k = kinds[2];

                if (!exists(k, id)) {
                    return ApiReply{404, "{\"error\":\"no such player\"}"};
                }
                const struct character &c = Character(id).rec();
                unsigned char buf[56];

                /* as #save writes it (god.cpp god_save): cn, keys, name, and the
		   2-byte temp with the 2 bytes after it */
                memcpy(buf, &id, 4);
                memcpy(buf + 4, (const unsigned char *)&c + offsetof(struct character, pass1), 4);
                memcpy(buf + 8, (const unsigned char *)&c + offsetof(struct character, pass2), 4);
                memcpy(buf + 12, c.name, 40);
                memcpy(buf + 52, (const unsigned char *)&c + offsetof(struct character, temp), 4);
                file->assign((const char *)buf, sizeof(buf));
                return ApiReply{200, name_of(k, id)};
            },
            r);
    if (r.status != 200) {
        WebServer::json(res, r.status, r.json);
        return;
    }
    std::string safe;
    for (char ch : r.json) {
        safe += isalnum((unsigned char)ch) ? ch : '_';
    }
    app().web.admin.audit(who.name, "save moa", "players/" + std::to_string(id) + " (" + r.json + ")", "", "");
    res.set_header("Content-Disposition", "attachment; filename=\"" + safe + ".moa\"");
    res.set_header("Cache-Control", "no-store");
    res.set_content(*file, "application/octet-stream");
}

void route_drivers(const httplib::Request &req, httplib::Response &res)
{
    AdminSession who;

    if (app().web.admin.check(req, res, "builder", false, who)) {
        run(res, who, [](Change &) { return item_drivers(); });
    }
}

void route_audit(const httplib::Request &req, httplib::Response &res)
{
    AdminSession who;

    if (app().web.admin.check(req, res, "admin", false, who)) {
        WebServer::json(res, 200,
                        app().web.admin.audit_list(clamp(param(req, "offset", 0), 0, 1 << 30),
                                                   clamp(param(req, "limit", 200), 1, 1000)));
    }
}

} // namespace

void admin_editor_setup(httplib::Server &server)
{
    const char *const kinds_re = "(char-templates|item-templates|players|items)";
    const std::string base = "/admin/api/";

    server.Get(base + "schema/([a-z-]+)", route_schema);
    server.Get(base + "item-drivers", route_drivers);
    server.Get(base + "audit", route_audit);
    server.Get(base + R"(players/(\d+)/moa)", route_moa);
    server.Get(base + kinds_re, route_list);
    server.Get(base + kinds_re + R"(/(\d+))", route_get);
    server.Put(base + kinds_re + R"(/(\d+))", route_put);
    server.Post(base + R"((char-templates|item-templates)/(\d+)/copy)", route_copy);
    server.Delete(base + R"((char-templates|item-templates)/(\d+))", route_delete);
}
