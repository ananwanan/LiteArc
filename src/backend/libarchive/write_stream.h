#pragma once
#include "../../core/filesystem/safe_output.h"
#include "compression_scan.h"

namespace ananarchiver::writer_detail {

Result<void> writeInputs(Operation& operation, const InputIndex& index,
                         detail::AtomicArchiveOutput& output);

} // namespace ananarchiver::writer_detail
