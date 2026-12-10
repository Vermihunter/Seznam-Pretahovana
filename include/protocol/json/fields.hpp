#pragma once

#include <nlohmann/json.hpp>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>
#include <utility>

namespace pretahovana::protocol::detail {
using Json = nlohmann::json;

inline int integer(const Json& value, const char* field, int min = 0,
                   int max = std::numeric_limits<int>::max()) {
    if (value.is_number_integer() && value >= min && value <= max)
        return value.get<int>();
    throw std::invalid_argument(std::string(field) + " must be an integer in range");
}

inline std::vector<int> holes(const Json& values, const char* field) {
    if (!values.is_array())
        throw std::invalid_argument(std::string(field) + " must be an array");
    std::vector<int> result;
    for (const auto& value : values)
        result.push_back(integer(value, field, 0, 36));
    return result;
}

template<class T>
std::optional<T> omitted(const Json& object, const char* key) {
    if (!object.contains(key)) return std::nullopt;
    return object.at(key).get<T>();
}

template<class T>
Json nullable(const std::optional<T>& value) {
    return value ? Json(*value) : Json(nullptr);
}

template<class T>
void put(Json& object, const char* key, const std::optional<T>& value) {
    if (value) object[key] = *value;
}
} // namespace pretahovana::protocol::detail
