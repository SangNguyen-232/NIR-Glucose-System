#pragma once

namespace nir {
namespace tmp117 {

// Read the latest conversion without changing the sensor's configuration.
// Returns nullptr on success and leaves the output unchanged on error.
const char *readTemperature(float &temperatureC);

} // namespace tmp117
} // namespace nir
