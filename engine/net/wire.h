#pragma once
// Bytes of the network packets, the code is re/wire.h of anvil. The names are those of this package: gruntz::ByteReader
// of core/bytes.h is another class, it reads files and throws.
#include "re/wire.h"

namespace gruntz::net {

using ByteWriter = re::net::WireWriter;
using ByteReader = re::net::WireReader;

}  // namespace gruntz::net
