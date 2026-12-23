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
 * The snapshot writer: a thread that writes the changes of
 * one world snapshot (record_db.h Change, taken between ticks by the
 * SlotTables' diff()) to world.db in one transaction, so a slow disk never
 * stalls a tick and the database always holds one consistent moment.
 *
 * After start() only this thread uses the Db. A batch that fails to commit
 * is kept and written together with the next one (only the newest version
 * of each record is kept), so nothing is lost while the database is
 * unavailable; failures are logged and counted.
 */
#ifndef OPENMERC_SNAPSHOT_H
#define OPENMERC_SNAPSHOT_H

#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

#include "storage/db/record_db.h"

class SnapshotWriter {
  public:
    struct Stats {
        long batches = 0;    /* committed */
        long records = 0;    /* written in them */
        long failures = 0;   /* commits that failed (retried) */
        double last_ms = 0;  /* the last commit's duration */
        size_t queued = 0;   /* batches waiting */
        size_t retrying = 0; /* changes kept from a failed batch */
    };

    SnapshotWriter() = default;
    ~SnapshotWriter()
    {
        stop();
    }
    SnapshotWriter(const SnapshotWriter &) = delete;
    SnapshotWriter &operator=(const SnapshotWriter &) = delete;

    void start(Db *db);
    bool running() const
    {
        return thread_.joinable();
    }
    /* queues one snapshot's changes (nothing to do if empty) */
    void submit(std::vector<Change> &&batch);
    /* waits until everything queued has been written (or has failed) */
    void drain();
    /* drain, one last try for failed changes, end the thread; false: that
       failed too, so changes are lost */
    bool stop();
    Stats stats();

  private:
    void run();
    bool write(std::vector<Change> &batch);

    Db *db_ = nullptr;
    std::thread thread_;
    std::mutex mutex_;
    std::condition_variable work_, idle_;
    std::deque<std::vector<Change>> queue_;
    std::vector<Change> retry_;
    bool stop_ = false, busy_ = false, lost_ = false;
    Stats stats_;
};

#endif
