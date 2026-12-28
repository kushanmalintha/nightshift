#pragma once

#include "core/json_reader.h"

#include <nlohmann/json.hpp>

#include <array>
#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace ns::core {

// Writes the changing state of objects to a list of values, or reads it back. A type lists its
// fields once, in a member `template <typename A> void serialize(A&)`, which serves both ways,
// so the two cannot disagree. Values carry no names: what is read must have been written by the
// same list of fields.
class Archive {
public:
    Archive() = default; // to write
    // To read what values() of a writing archive gave.
    explicit Archive(nlohmann::json values) : values_(std::move(values)), reading_(true) {
        require(values_.is_array(), "not a list of values");
    }

    bool reading() const { return reading_; }
    const nlohmann::json& values() const { return values_; }
    // Throws core::ConfigError if something is left unread.
    void finished() const {
        require(!reading_ || next_ == values_.size(), "more values than expected");
    }
    // Throws core::ConfigError unless what was read makes sense.
    static void require(bool holds, const char* otherwise) {
        if (!holds) {
            throw ConfigError(std::string("saved state: ") + otherwise);
        }
    }

    template <typename... T>
    void operator()(T&... fields) {
        (value(fields), ...);
    }

    // A list whose length the level fixes: each element is taken up where it is.
    template <typename T>
    void each(std::vector<T>& list) {
        std::size_t size = list.size();
        value(size);
        require(size == list.size(), "a list of the wrong length");
        for (T& element : list) {
            value(element);
        }
    }

private:
    template <typename T>
    void value(T& field) {
        if constexpr (std::is_arithmetic_v<T> || std::is_same_v<T, std::string>) {
            scalar(field);
        } else if constexpr (std::is_enum_v<T>) {
            auto number = static_cast<std::underlying_type_t<T>>(field);
            scalar(number);
            field = static_cast<T>(number);
        } else if constexpr (requires { T::length(); field[0]; }) { // a glm vector
            for (int i = 0; i < static_cast<int>(T::length()); ++i) {
                scalar(field[i]);
            }
        } else {
            field.serialize(*this);
        }
    }

    // Longer lists than any mission has: a damaged file must not ask for all of memory.
    std::size_t length(std::size_t size) {
        scalar(size);
        require(size <= 100000, "a list too long to be real");
        return size;
    }

    template <typename T>
    void value(std::vector<T>& list) {
        const std::size_t size = length(list.size());
        if (reading_) {
            list.resize(size);
        }
        for (T& element : list) {
            value(element);
        }
    }

    void value(std::vector<bool>& list) {
        const std::size_t size = length(list.size());
        if (reading_) {
            list.resize(size);
        }
        for (std::size_t i = 0; i < size; ++i) {
            bool element = list[i];
            scalar(element);
            list[i] = element;
        }
    }

    template <typename T, std::size_t N>
    void value(std::array<T, N>& list) {
        for (T& element : list) {
            value(element);
        }
    }

    // The value of an empty one is made by `blank`, which types without a default need.
    template <typename T>
    void value(std::optional<T>& field) {
        bool there = field.has_value();
        scalar(there);
        if (!there) {
            field.reset();
            return;
        }
        if (!field) {
            field.emplace();
        }
        value(*field);
    }

    template <typename T>
    void value(std::set<T>& set) {
        std::vector<T> list(set.begin(), set.end());
        value(list);
        set = std::set<T>(list.begin(), list.end());
    }

    template <typename K, typename V>
    void value(std::map<K, V>& map) {
        std::vector<std::pair<K, V>> list(map.begin(), map.end());
        const std::size_t size = length(list.size());
        if (reading_) {
            list.resize(size);
        }
        for (auto& [key, item] : list) {
            value(key);
            value(item);
        }
        map = std::map<K, V>(list.begin(), list.end());
    }

    template <typename T>
    void scalar(T& field) {
        if (!reading_) {
            values_.push_back(field);
            return;
        }
        require(next_ < values_.size(), "fewer values than expected");
        const nlohmann::json& found = values_[next_++];
        if constexpr (std::is_same_v<T, std::string>) {
            require(found.is_string(), "text expected");
        } else if constexpr (std::is_same_v<T, bool>) {
            require(found.is_boolean(), "true or false expected");
        } else {
            require(found.is_number(), "a number expected");
        }
        field = found.get<T>();
    }

    nlohmann::json values_ = nlohmann::json::array();
    std::size_t next_ = 0;
    bool reading_ = false;
};

} // namespace ns::core
