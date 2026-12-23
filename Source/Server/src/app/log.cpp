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
 * The server log (see log.h).
 */
#include <cctype>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <ctime>

#include "app/log.h"
#include "app/app.h"

/* a line worth showing on the console while the server runs: the legacy
   code has no log levels, so this goes by the wording of its problem
   messages ("... failed", "PANIC", "Server too slow", "Unknown ...") */
bool Log::is_warning(const char *text)
{
    static const char *const words[] = {
            "error", "fail", "panic", "too slow", "unknown", "illegal", "corrupt", "garbage", "bad coord",
    };
    char low[1300];
    size_t n;

    if (strstr(text, "Challenge failed")) /* a wrong login: routine */
    {
        return false;
    }
    for (n = 0; text[n] && n < sizeof(low) - 1; n++) {
        low[n] = (char)tolower((unsigned char)text[n]);
    }
    low[n] = 0;
    for (const char *w : words) {
        if (strstr(low, w)) {
            return true;
        }
    }
    return false;
}

void Log::set_listener(LogListener l)
{
    std::lock_guard<std::mutex> lock(mutex);

    listener = l;
}

LogEcho Log::echo(void) const
{
    return (LogEcho)echo_mode.load();
}

void Log::configure(void)
{
    std::lock_guard<std::mutex> lock(mutex);

    max_bytes = (long)(app().config.get_double("log_max_mb", 50) * 1024 * 1024);
    warnings = app().config.get_int("console_warnings", 1) != 0;
    iso = strcmp(app().config.get("log_time_format", "classic"), "iso") == 0;
    keep = app().config.get_int("log_keep", 5);
    if (keep < 1) {
        keep = 1;
    }
}

void Log::set_echo(LogEcho mode)
{
    echo_mode = (int)mode;
}

void Log::echo_for_console(void)
{
    set_echo(warnings ? LogEcho::warnings : LogEcho::none);
}

const char *Log::file_name(void) const
{
    return path;
}

/* <log>.<keep-1> -> <log>.<keep>, ..., <log> -> <log>.1, then a new <log>
   (mutex held) */
void Log::rotate_locked(void)
{
    char from[512], to[512];
    int n;

    fclose(fp);
    for (n = keep - 1; n >= 1; n--) {
        snprintf(from, sizeof(from), "%s.%d", path, n);
        snprintf(to, sizeof(to), "%s.%d", path, n + 1);
        rename(from, to);
    }
    snprintf(to, sizeof(to), "%s.1", path);
    rename(path, to);
    fp = fopen(path, "a");
    if (!fp) {
        fp = stderr; /* keep logging somewhere */
    }
}

void Log::line(const char *text, bool warn)
{
    std::lock_guard<std::mutex> lock(mutex);
    struct tm tm;
    time_t t;
    char stamp[32];

    time(&t);
    localtime_r(&t, &tm);
    if (iso) {
        strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S: ", &tm);
    } else {
        snprintf(stamp, sizeof(stamp), "%02d.%02d.%02d %02d:%02d:%02d: ", tm.tm_mday, tm.tm_mon + 1, tm.tm_year - 100,
                 tm.tm_hour, tm.tm_min, tm.tm_sec);
    }

    if (!fp) {
        fprintf(stderr, "%s\n", text); /* a CLI command before any log is open */
        return;
    }
    if (reopen && fp != stdout && fp != stderr) {
        reopen = 0;
        fclose(fp);
        fp = fopen(path, "a");
        if (!fp) {
            fp = stderr;
        }
        fprintf(fp, "%sSIGHUP: re-opened the log\n", stamp);
    }
    fprintf(fp, "%s%s\n", stamp, text);
    fflush(fp);
    if (fp != stdout) {
        std::string stamped = std::string(stamp) + text;

        if (listener) {
            listener(stamped.c_str(), warn, (LogEcho)echo_mode.load()); /* the console decides */
        } else if (echo_mode == (int)LogEcho::all) {
            fprintf(stdout, "%s\n", stamped.c_str());
            fflush(stdout);
        }
    }
    if (max_bytes > 0 && fp != stdout && fp != stderr && ftell(fp) >= max_bytes) {
        rotate_locked();
    }
}

void Log::locked(const std::function<void()> &f)
{
    std::lock_guard<std::mutex> lock(mutex);

    f();
}

void Log::terminal_line(const char *text)
{
    std::lock_guard<std::mutex> lock(mutex);

    fprintf(stdout, "%s\n", text);
    fflush(stdout);
}

std::vector<std::string> Log::tail(int n)
{
    std::vector<std::string> lines;
    std::string chunk, data;
    FILE *f;
    long size, pos;
    int newlines = 0;

    {
        std::lock_guard<std::mutex> lock(mutex);
        f = fopen(path, "r");
    }
    if (!f) {
        return lines;
    }
    fseek(f, 0, SEEK_END);
    size = pos = ftell(f);
    /* read backwards in blocks until there are n+1 newlines (or the start) */
    while (pos > 0 && newlines <= n) {
        long len = pos >= 65536 ? 65536 : pos;

        pos -= len;
        chunk.resize((size_t)len);
        fseek(f, pos, SEEK_SET);
        if (fread(&chunk[0], 1, (size_t)len, f) != (size_t)len) {
            break;
        }
        for (char c : chunk) {
            newlines += c == '\n';
        }
        data = chunk + data;
    }
    fclose(f);
    (void)size;

    size_t start = data.size(), end = data.size();
    if (end && data[end - 1] == '\n') {
        end--;
    }
    while ((int)lines.size() < n && end > 0) {
        start = data.rfind('\n', end - 1);
        start = start == std::string::npos ? 0 : start + 1;
        lines.insert(lines.begin(), data.substr(start, end - start));
        if (start == 0) {
            break;
        }
        end = start - 1;
    }
    return lines;
}

int Log::open(const char *file, bool tee)
{
    if (!file && !tee) {
        fp = stdout;
        return 0;
    }
    if (file) {
        path = file;
    }
    fp = fopen(path, "a");
    if (!fp) {
        fprintf(stderr, "merc-server: cannot open log %s: %s\n", path, strerror(errno));
        return -1;
    }
    echo_mode = (int)(tee ? LogEcho::all : LogEcho::none);
    return 0;
}

void Log::close(void)
{
    std::lock_guard<std::mutex> lock(mutex);

    if (fp && fp != stdout && fp != stderr) {
        fclose(fp);
    }
    fp = nullptr; /* later lines go to stderr, as before any log was opened */
}
