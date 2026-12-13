#pragma once

#include <nlohmann/json.hpp>

#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace pretahovana::protocol::detail {
using Json = nlohmann::json;

template <class Integer = int>
inline Integer integer(const Json& value, const char* field, Integer min = 0,
                       Integer max = std::numeric_limits<Integer>::max()) {
    if (value.is_number_unsigned()) {
        const auto n = value.get<Json::number_unsigned_t>();
        if (std::cmp_greater_equal(n, min) && std::cmp_less_equal(n, max))
            return static_cast<Integer>(n);
    } else if (value.is_number_integer()) {
        const auto n = value.get<Json::number_integer_t>();
        if (n >= min && n <= max)
            return static_cast<Integer>(n);
    }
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

template <class T>
std::optional<T> omitted(const Json& object, const char* key) {
    if (!object.contains(key))
        return std::nullopt;
    return object.at(key).get<T>();
}

template <class T>
Json nullable(const std::optional<T>& value) {
    return value ? Json(*value) : Json(nullptr);
}

template <class T>
void put(Json& object, const char* key, const std::optional<T>& value) {
    if (value)
        object[key] = *value;
}
} // namespace pretahovana::protocol::detail
