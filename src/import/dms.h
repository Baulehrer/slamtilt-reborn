#pragma once
#include "import/media.h"
namespace slam::media {
bool is_dms(const Bytes& file);
// Unpacks a DMS disk image to a standard 880 KiB ADF. Throws with a plain
// reason (damaged track, password protected, ...).
Bytes dms_to_adf(const Bytes& dms);
}
