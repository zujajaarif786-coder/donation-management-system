#include "Donor.hpp"

namespace dms {

std::string donorTypeToString(DonorType type) {
    switch (type) {
        case DonorType::Individual: return "Individual";
        case DonorType::Corporate:  return "Corporate";
    }
    throw std::invalid_argument("Unknown DonorType enum value.");
}

DonorType donorTypeFromString(const std::string& value) {
    if (value == "Individual") return DonorType::Individual;
    if (value == "Corporate")  return DonorType::Corporate;
    throw std::invalid_argument("Invalid donor type string: '" + value + "'");
}

} // namespace dms
