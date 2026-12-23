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
 * The snapshot writer (snapshot.h).
 */
#include <algorithm>
#include <chrono>
#include <map>
#include <utility>

#include "storage/db/db.h"
#include "storage/snapshot.h"
#include "core/server.h"
#include "app/game_log.h"

void SnapshotWriter::start(Db *db)
{
    stop();
    db_ = db;
    stop_ = lost_ = false;
    thread_ = std::thread(&SnapshotWriter::run, this);
}

void SnapshotWriter::submit(std::vector<Change> &&batch)
{
    if (batch.empty()) {
        return;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);

        queue_.push_back(std::move(batch));
        if (queue_.size() > 3) {
            xlog("WARNING: storage sqlite: %zu snapshots waiting to be written (the disk is slow?)", queue_.size());
        }
    }
    work_.notify_one();
}

void SnapshotWriter::drain()
{
    std::unique_lock<std::mutex> lock(mutex_);

    idle_.wait(lock, [this] { return (queue_.empty() && !busy_) || !thread_.joinable(); });
}

bool SnapshotWriter::stop()
{
    if (!thread_.joinable()) {
        return !lost_;
    }
    {
        std::lock_guard<std::mutex> lock(mutex_);

        stop_ = true;
    }
    work_.notify_one();
    thread_.join();
    return !lost_;
}

SnapshotWriter::Stats SnapshotWriter::stats()
{
    std::lock_guard<std::mutex> lock(mutex_);
    Stats s = stats_;

    s.queued = queue_.size();
    s.retrying = retry_.size();
    return s;
}

/* <batch> in one transaction, each table's run of changes together */
bool SnapshotWriter::write(std::vector<Change> &batch)
{
    Transaction tx(*db_);
    bool ok = tx.ok();

    for (size_t i = 0; ok && i < batch.size();) {
        size_t j = i;

        while (j < batch.size() && batch[j].table == batch[i].table) {
            j++;
        }
        ok = batch[i].table->write(*db_, batch.data() + i, batch.data() + j);
        i = j;
    }
    return ok && tx.commit();
}

/* the failed changes first, then the new ones; one entry per record (the newest) */
static std::vector<Change> merge(std::vector<Change> &&old, std::vector<Change> &&add)
{
    std::map<std::pair<const SlotTable *, size_t>, size_t> where;
    std::vector<Change> out;

    for (std::vector<Change> *v : {&old, &add}) {
        for (Change &c : *v) {
            auto key = std::make_pair(c.table, c.id);
            auto it = where.find(key);

            if (it != where.end()) {
                out[it->second] = std::move(c);
            } else {
                where[key] = out.size();
                out.push_back(std::move(c));
            }
        }
    }
    /* keep each table's changes together (stable: the order inside stays) */
    std::stable_sort(out.begin(), out.end(), [](const Change &a, const Change &b) { return a.table < b.table; });
    return out;
}

void SnapshotWriter::run()
{
    for (;;) {
        std::vector<Change> batch;
        bool last = false;

        {
            std::unique_lock<std::mutex> lock(mutex_);

            work_.wait(lock, [this] { return !queue_.empty() || stop_; });
            if (queue_.empty()) {
                last = true; /* stopping: only the failed changes are left, if any */
                if (retry_.empty()) {
                    break;
                }
            } else {
                batch = std::move(queue_.front());
                queue_.pop_front();
            }
            batch = merge(std::move(retry_), std::move(batch));
            retry_.clear();
            busy_ = true;
        }

        auto t0 = std::chrono::steady_clock::now();
        bool ok = write(batch);
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();

        {
            std::lock_guard<std::mutex> lock(mutex_);

            if (ok) {
                stats_.batches++;
                stats_.records += (long)batch.size();
                stats_.last_ms = ms;
            } else {
                stats_.failures++;
                retry_ = std::move(batch);
                xlog("ERROR: storage sqlite: a snapshot (%zu changes) could not be written: %s%s", retry_.size(),
                     db_->error().c_str(), last ? "; giving up (stopping)" : "; retried with the next one");
                if (last) {
                    lost_ = true;
                    retry_.clear();
                }
            }
            busy_ = false;
        }
        idle_.notify_all();
        if (last) {
            break;
        }
    }
    idle_.notify_all();
}
