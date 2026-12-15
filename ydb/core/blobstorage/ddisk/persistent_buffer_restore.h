#pragma once

#include "persistent_buffer.h"

#include <vector>

namespace NKikimr::NDDisk {

    // A record descriptor read from a data header during persistent buffer restore.
    struct TPersistentBufferRestoreCandidate {
        TPersistentBufferRecordId Id;
        // Write sequence of the data header (TPersistentBufferHeader::RecordLsn). Headers written
        // without the sequence (before it was introduced, or by an older binary) carry 0.
        ui64 Sequence = 0;
        // Record.Sectors[0] is the header sector, the rest are data sectors.
        TPersistentBuffer::TRecord Record;
        // Every data sector matches its checksum.
        bool Valid = false;
    };

    // Chooses the candidates that restore keeps. Returns their indexes in increasing order.
    std::vector<size_t> SelectRestoredPersistentBufferRecords(const std::vector<TPersistentBufferRestoreCandidate>& candidates);

} // NKikimr::NDDisk
