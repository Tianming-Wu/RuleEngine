/*
    Rule Engine template for C++.
    Author: Tianming Wu <https://github.com/Tianming-Wu>
    (c) 2026

    This is free software under the MIT License. See LICENSE for details.

    This is a header-only library that provides a simple and efficient way to create and manage rules in C++.

    This implementation is Plain-Rule engine, where there are multiple rules in the same list,
    and the rules are executed in order until one of them matched.

    It also has an compatible layer with SharedCppLib2.
    If RE_USE_SCL2_BYTEARRAY, SharedCppLib2's std::bytearray will be used instead of REByteArray for
    the load/save interface. 
*/

#pragma once

#include <map>
#include <vector>
#include <cstdint>
#include <stdexcept>
#include <type_traits>
#include <concepts>
#include <string>
#include <filesystem>
#include <iomanip>
#include <optional>

// Optional support for C++23 generator, which can be used to list rules without copying them all at once.
#if __cpp_lib_generator > 202110L
    #include <generator>
#endif

#ifndef RE_USE_SCL2_BYTEARRAY

// Helper class for I/O of rules.
// Highly optimized, and discarded many confusing naming and structure from SharedCppLib2's bytearray.
// It is now much easier and clearer to use.
// You can find the example usage in the test file.
class REByteArray : private std::vector<uint8_t> {
    using base_type = std::vector<uint8_t>;
public:
    REByteArray() = default;
    REByteArray(const std::vector<uint8_t>& data)
        : std::vector<uint8_t>(data) {}
    REByteArray(std::vector<uint8_t>&& data)
        : std::vector<uint8_t>(std::move(data)) {}

    REByteArray(const REByteArray& other) = default;
    REByteArray(REByteArray&& other) noexcept = default;
    REByteArray& operator=(const REByteArray& other) = default;
    REByteArray& operator=(REByteArray&& other) noexcept = default;


    void insert(size_t pos, REByteArray data) { this->base_type::insert(this->begin() + pos, data.begin(), data.end()); }
    void insert(REByteArray data) { this->base_type::insert(this->begin() + write_pointer, data.begin(), data.end()); }
    void append(REByteArray data) { this->base_type::insert(this->end(), data.begin(), data.end()); }

    void insert(size_t pos, const std::vector<uint8_t>& data) { this->base_type::insert(this->begin() + pos, data.begin(), data.end()); }
    void insert(const std::vector<uint8_t>& data) { this->base_type::insert(this->begin() + write_pointer, data.begin(), data.end()); }
    void append(const std::vector<uint8_t>& data) { this->base_type::insert(this->end(), data.begin(), data.end()); }

    void insert(size_t pos, const uint8_t* data, size_t length) { this->base_type::insert(this->begin() + pos, data, data + length); }
    void insert(const uint8_t* data, size_t length) { this->base_type::insert(this->begin() + write_pointer, data, data + length); }
    void append(const uint8_t* data, size_t length) { this->base_type::insert(this->end(), data, data + length); }

    void insert(size_t pos, std::byte byte) { this->insert(pos, static_cast<uint8_t>(byte)); }
    void insert(std::byte byte) { this->insert(write_pointer, static_cast<uint8_t>(byte)); }
    void append(std::byte byte) { this->insert(this->size(), static_cast<uint8_t>(byte)); }

    template<typename T>
    requires std::is_trivially_copyable_v<T>
    void insert(size_t pos, const T& data) {
        const uint8_t* rawData = reinterpret_cast<const uint8_t*>(&data);
        this->base_type::insert(this->begin() + pos, rawData, rawData + sizeof(T));
    }

    template<typename T>
    requires std::is_trivially_copyable_v<T>
    void insert(const T& data) {
        const uint8_t* rawData = reinterpret_cast<const uint8_t*>(&data);
        this->base_type::insert(this->begin() + write_pointer, rawData, rawData + sizeof(T));
    }

    template<typename T>
    requires std::is_trivially_copyable_v<T>
    void append(const T& data) {
        const uint8_t* rawData = reinterpret_cast<const uint8_t*>(&data);
        this->base_type::insert(this->end(), rawData, rawData + sizeof(T));
    }

    // For string, it is stored as length + data.
    // Length is uint32_t.
    void insert(size_t pos, const std::string& str) {
        uint32_t length = static_cast<uint32_t>(str.size());
        this->insert<uint32_t>(pos, length);
        this->insert(pos + sizeof(length), reinterpret_cast<const uint8_t*>(str.data()), str.size());
    }
    void insert(const std::string& str) { this->insert(write_pointer, str); }
    void append(const std::string& str) { this->insert(this->size(), str); }

    // wstring the same. User is responsible for using the right pair of insert and read,
    // otherwise it 99.99% goes wrong (except if the string is empty).
    void insert(size_t pos, const std::wstring& str) {
        uint32_t length = static_cast<uint32_t>(str.size());
        this->insert<uint32_t>(pos, length);
        this->insert(pos + sizeof(length), reinterpret_cast<const uint8_t*>(str.data()), str.size() * sizeof(wchar_t));
    }
    void insert(const std::wstring& str) { this->insert(write_pointer, str); }
    void append(const std::wstring& str) { this->insert(this->size(), str); }

    // Raw string: stores only the character data, without a length prefix.
    // Use when the length is known from external context (e.g., fixed-width fields, protocol headers).
    void insertRawString(size_t pos, const std::string& str) {
        this->insert(pos, reinterpret_cast<const uint8_t*>(str.data()), str.size());
    }
    void insertRawString(const std::string& str) { insertRawString(write_pointer, str); }
    void appendRawString(const std::string& str) { insertRawString(this->size(), str); }

    void insertRawWString(size_t pos, const std::wstring& str) {
        this->insert(pos, reinterpret_cast<const uint8_t*>(str.data()), str.size() * sizeof(wchar_t));
    }
    void insertRawWString(const std::wstring& str) { insertRawWString(write_pointer, str); }
    void appendRawWString(const std::wstring& str) { insertRawWString(this->size(), str); }

    // We support stl-compatible containers of trivially copyable types.
    // User is responsible for using the right pair of insert and read.
    // Container is stored as length + element_size + <data>.
    template<typename ContainerType>
    requires requires { ContainerType::value_type; } && std::is_trivially_copyable_v<typename ContainerType::value_type>
    void insertContainer(size_t pos, const ContainerType& container) {
        insert(pos, static_cast<uint32_t>(container.size()));
        insert(pos + sizeof(uint32_t), static_cast<uint32_t>(sizeof(typename ContainerType::value_type)));
        insert(pos + 2*sizeof(uint32_t), reinterpret_cast<const uint8_t*>(container.data()), container.size() * sizeof(typename ContainerType::value_type));
    }

    void insertByte(size_t pos, uint8_t byte) { this->insert(pos, byte); }
    void insertByte(uint8_t byte) { this->insert(write_pointer, byte); }
    void appendByte(uint8_t byte) { this->insert(this->size(), byte); }


    template<typename T>
    requires std::is_trivially_copyable_v<T>
    T read() const {
        if (!available<T>()) throw std::out_of_range("Not enough bytes available for reading.");
        T data;
        std::memcpy(&data, this->data() + read_pointer, sizeof(T));
        read_pointer += sizeof(T);
        return data;
    }

    // If data is changed, the content of the array will be changed as well.
    // Not quite safe, user is responsible for the life cycle of the data, 
    // and make sure array size is not modified in the lifetype of the reference.
    template<typename T>
    requires std::is_trivially_copyable_v<T>
    T& getref() {
        if (!available<T>()) throw std::out_of_range("Not enough bytes available for reading.");
        T& data = *reinterpret_cast<T*>(this->data() + read_pointer);
        read_pointer += sizeof(T);
        return data;
    }

    std::string readString() const {
        if (!available<uint32_t>()) throw std::out_of_range("Not enough bytes available for string size");
        uint32_t length = read<uint32_t>();
        if (length == 0) return std::string();
        if (!bytesAvailable(length)) throw std::out_of_range("Not enough bytes available for string data");
        std::string str(length, '\0');
        std::memcpy(&str[0], this->data() + read_pointer, length);
        read_pointer += length;
        return str;
    }

    std::wstring readWString() const {
        if (!available<uint32_t>()) throw std::out_of_range("Not enough bytes available for string size");
        uint32_t length = read<uint32_t>();
        if (length == 0) return std::wstring();
        if (!bytesAvailable(length * sizeof(wchar_t))) throw std::out_of_range("Not enough bytes available for string data");
        std::wstring str(length, L'\0');
        std::memcpy(&str[0], this->data() + read_pointer, length * sizeof(wchar_t));
        read_pointer += length * sizeof(wchar_t);
        return str;
    }

    // Raw string: reads bare character data without a length prefix.
    // charCount is the number of characters to read (for char, this equals byte count).
    std::string readRawString(size_t charCount) const {
        if (charCount == 0) return std::string();
        if (!bytesAvailable(charCount)) throw std::out_of_range("Not enough bytes available for raw string data");
        std::string str(charCount, '\0');
        std::memcpy(&str[0], this->data() + read_pointer, charCount);
        read_pointer += charCount;
        return str;
    }

    std::wstring readRawWString(size_t charCount) const {
        if (charCount == 0) return std::wstring();
        if (!bytesAvailable(charCount * sizeof(wchar_t))) throw std::out_of_range("Not enough bytes available for raw wstring data");
        std::wstring str(charCount, L'\0');
        std::memcpy(&str[0], this->data() + read_pointer, charCount * sizeof(wchar_t));
        read_pointer += charCount * sizeof(wchar_t);
        return str;
    }

    template<typename ContainerType>
    requires requires { ContainerType::value_type; } && std::is_trivially_copyable_v<typename ContainerType::value_type>
    ContainerType readContainer() const {
        if (!available<uint32_t>()) throw std::out_of_range("Not enough bytes available for container size");
        uint32_t length = read<uint32_t>();
        if (length == 0) return ContainerType();
        if (!available<uint32_t>()) throw std::out_of_range("Not enough bytes available for element size");
        uint32_t element_size = read<uint32_t>();
        if (element_size != sizeof(typename ContainerType::value_type)) throw std::runtime_error("Element size does not match container's value type size");
        if (!bytesAvailable(length * element_size)) throw std::out_of_range("Not enough bytes available for container data");
        ContainerType container(length);
        std::memcpy(container.data(), this->data() + read_pointer, length * element_size);
        read_pointer += length * element_size;
        return container;
    }

    REByteArray readBytes(size_t length) const {
        if (!bytesAvailable(length)) throw std::out_of_range("Not enough bytes available for reading.");
        base_type data(this->data() + read_pointer, this->data() + read_pointer + length);
        read_pointer += length;
        return data;
    }


    // specialized factory functions
    // These functions consider the entire content as a single value,
    // and read_pointer is not used.

    static REByteArray fromTriviallyCopyable(const auto& data) {
        REByteArray arr;
        arr.append(data);
        return arr;
    }

    template<typename T>
    requires std::is_trivially_copyable_v<T>
    const T& as() const {
        if (!canbe<T>()) throw std::out_of_range("Size of data does not match type size.");
        return *reinterpret_cast<const T*>(this->data());
    }

    static REByteArray fromString(const std::string& str) {
        REByteArray data;
        data.append(str);
        return data;
    }

    // this consider the entire content as a string, read pointer is ignored.
    std::string toString() const {
        seekr(0); // Ensure we read from the beginning of the array
        if (this->empty()) return std::string();
        size_t content_length = read<uint32_t>();
        if (content_length == 0) return std::string();
        return std::string(reinterpret_cast<const char*>(this->data() + sizeof(uint32_t)), content_length);
    }

    static REByteArray fromWString(const std::wstring& str) {
        REByteArray data;
        data.append(str);
        return data;
    }

    std::wstring toWString() const {
        seekr(0); // Ensure we read from the beginning of the array
        if (this->empty()) return std::wstring();
        size_t content_length = read<uint32_t>();
        if (content_length == 0) return std::wstring();
        std::wstring str(content_length, L'\0');
        std::memcpy(&str[0], this->data() + sizeof(uint32_t), content_length * sizeof(wchar_t));
        return str;
    }


    size_t size() const { return this->base_type::size(); }
    void clear() { this->base_type::clear(); write_pointer = 0; read_pointer = 0; }

    // Check if there are at least length bytes available for reading.
    bool bytesAvailable(size_t length) const { return (read_pointer + length <= this->size()); }

    // Check how many bytes are remaining for reading.
    size_t remaining() const { return this->size() - read_pointer; }

    // Check if there is at least sizeof(T) bytes available for reading.
    // Warning: size_t is also considered as content, so available<size_t>()
    // is usually 8 bytes, and does not use its content. Use bytesAvailable instead.
    template<typename T>
    requires std::is_trivially_copyable_v<T>
    bool available() const { return bytesAvailable(sizeof(T)); }

    // Check if the content can be interpreted as type T.
    // If true, it can then be used by as<T>.
    template<typename T>
    requires std::is_trivially_copyable_v<T>
    bool canbe() const { return size() == sizeof(T); }

    static constexpr size_t seek_end = static_cast<size_t>(-1);

    // Change read cursor position. If pos is seek_end, it will seek to the end of the array.
    void seekr(size_t pos) const {
        pos = (pos == seek_end) ? this->size() : pos;
        if (pos > this->size()) throw std::out_of_range("Seek position is out of range.");
        read_pointer = pos;
    }

    // Change write cursor position. If pos is seek_end, it will seek to the end of the array.
    void seekw(size_t pos) {
        pos = (pos == seek_end) ? this->size() : pos;
        if (pos > this->size()) throw std::out_of_range("Seek position is out of range.");
        write_pointer = pos;
    }

    size_t tellr() const { return read_pointer; }
    size_t tellw() const { return write_pointer; }

private:
    size_t write_pointer = 0;
    mutable size_t read_pointer = 0;
};

#endif // ifndef RE_USE_SCL2_BYTEARRAY

template<typename InputType, typename OutputType, typename IdentifierType = int>
class Basic_RERule {
public:
    using input_type = InputType;
    using output_type = OutputType;
    using id_type = IdentifierType;

    id_type uid; // The priority of the rule, lower value means higher priority
    
    // If the rule matches the input, return true. Otherwise, return false.
    virtual bool match(const InputType& input) const = 0;

    // What is the result of the evaluation if the rule matches.
    // You can use this to construct specific output based on the input.
    // For example, directory matching, and replace certain part of the input with certain
    // pattern. This is your part.
    virtual OutputType evaluate(const InputType& input) const = 0;

    // Used for sorting rules based on priority.
    // Rules with the same priority leads to Undefined Behavior. Priority should be unique for each rule.
    // Or, override your own operator to ensure the bahavior is consistent.
    virtual bool operator<(const Basic_RERule& other) const {
        if (this->uid == other.uid)
            throw std::runtime_error("[RuleEngine] Rules cannot have the same uid.");
        return this->uid < other.uid;
    }

    // These are I/O functions for the rule. Check example usage.
    #ifdef RE_USE_SCL2_BYTEARRAY
        // Follows SharedCppLib2's generic_load / generic_dump convention.
        virtual void load(const std::bytearray_view& data) = 0;
        virtual std::bytearray dump() const = 0;
    #else
        virtual bool read(const REByteArray& data) = 0;
        virtual REByteArray dump() const = 0;
    #endif
};


enum class RuleEnginePolicy : uint16_t {
    None = 0,
    Readonly = 1 << 0,
    InstantSave = 1 << 1, // Is not compatible with Readonly, and will crash if both are set.
};

inline constexpr RuleEnginePolicy operator|(RuleEnginePolicy a, RuleEnginePolicy b) noexcept { using T = std::underlying_type_t<RuleEnginePolicy>; return static_cast<RuleEnginePolicy>(static_cast<T>(a) | static_cast<T>(b)); } inline constexpr RuleEnginePolicy operator^(RuleEnginePolicy a, RuleEnginePolicy b) noexcept { using T = std::underlying_type_t<RuleEnginePolicy>; return static_cast<RuleEnginePolicy>(static_cast<T>(a) ^ static_cast<T>(b)); } inline constexpr RuleEnginePolicy operator&(RuleEnginePolicy a, RuleEnginePolicy b) noexcept { using T = std::underlying_type_t<RuleEnginePolicy>; return static_cast<RuleEnginePolicy>(static_cast<T>(a) & static_cast<T>(b)); } inline constexpr RuleEnginePolicy operator~(RuleEnginePolicy a) noexcept { using T = std::underlying_type_t<RuleEnginePolicy>; return static_cast<RuleEnginePolicy>(~static_cast<T>(a)); }


template<typename RuleType>
requires std::derived_from<RuleType, Basic_RERule<typename RuleType::input_type, typename RuleType::output_type, typename RuleType::id_type>>
class Basic_RuleEngine {
public:
    using rule_type = RuleType;
    using id_type = typename RuleType::id_type;
    using input_type = typename RuleType::input_type;
    using output_type = typename RuleType::output_type;

    constexpr static size_t id_type_size = sizeof(id_type);

#pragma pack(push, 1)
    struct EngineHeader {
        uint16_t version = 1;
        uint32_t rule_count = 0;
        id_type next_available_uid = 0;
        char fill[10 - id_type_size] = {0}; // fill the rest of the header to make it 16 bytes.
    }; // header should be 16 bytes.
    static_assert(sizeof(EngineHeader) == 16, "EngineHeader should be 16 bytes.");
#pragma pack(pop)
    
    Basic_RuleEngine(const std::filesystem::path& file_path)
        : file_path(file_path)
    {}
    Basic_RuleEngine(const std::filesystem::path& file_path, RuleEnginePolicy policy)
        : file_path(file_path), engine_policy(policy)
    {}
    virtual ~Basic_RuleEngine() = default;

    #ifdef RE_USE_SCL2_BYTEARRAY
        using bytearray_type = std::bytearray;
    #else
        using bytearray_type = REByteArray;
    #endif

    bool loadRules() {
        ruleset.clear();

        // No file, just return true with empty ruleset.
        if (!std::filesystem::exists(file_path)) return true;

        std::ifstream ifs(file_path, std::ios::binary);
        if (!ifs) {
            throw std::runtime_error("[RuleEngine] Failed to open file for reading: " + file_path.string());
        }

        #ifdef RE_USE_SCL2_BYTEARRAY
            std::bytearray orig_data;
            if (!orig_data.readAllFromStream(ifs)) {
                throw std::runtime_error("[RuleEngine] Failed to read file: " + file_path.string());
            }
        #else
            REByteArray data;
            ifs.seekg(0, std::ios::end);
            size_t file_size = ifs.tellg();
            ifs.seekg(0, std::ios::beg);
            data.resize(file_size);
            ifs.read(reinterpret_cast<char*>(data.data()), file_size);
            if (!ifs) {
                throw std::runtime_error("[RuleEngine] Failed to read file: " + file_path.string());
            }
        #endif

        // SharedCppLib2's bytearray requires a view copy to use the read functions.
        #ifdef RE_USE_SCL2_BYTEARRAY
            std::bytearray_view data (orig_data);
        #endif

        // luckily, from now on most of the API from REByteArray and std::bytearray are the same.
        EngineHeader header = data.read<EngineHeader>();

        if (header.version != 1) {
            throw std::runtime_error("[RuleEngine] Unsupported rule engine version: " + std::to_string(header.version));
        }

        next_available_uid = header.next_available_uid;

        size_t actual_rule_count = 0;
        while (actual_rule_count < header.rule_count) {
            #ifdef RE_USE_SCL2_BYTEARRAY
                rule_type rule;
                rule.load(data);
            #else
                rule_type rule;
                if (!rule.read(data)) {
                    throw std::runtime_error("[RuleEngine] Failed to read a rule from data.");
                }
            #endif
            ruleset[rule.uid] = std::move(rule);

            // yes, remaining() are the same.
            if (data.remaining() == 0) break;
        }

        if (actual_rule_count != header.rule_count) {
            throw std::runtime_error("[RuleEngine] Rule count mismatch. Expected: " + std::to_string(header.rule_count) + ", Actual: " + std::to_string(actual_rule_count));
        }

        return true;
    }

    bool addRule(rule_type&& rule) {
        if (hasPolicy(RuleEnginePolicy::Readonly))
            throw std::runtime_error("[RuleEngine] Cannot add rule to a readonly engine.");
        
        // uid is distributed by the engine.
        // Next available value will be used.
        id_type new_uid = next_available_uid;

        // Add the rule to the ruleset, and update next_available_uid.
        rule.uid = new_uid;
        ruleset[new_uid] = std::move(rule);

        // Increment next_available_uid until it is not used by any existing rule.
        // The last uid was recycled.
        // Find the next available uid.
        while (hasRuleById(++next_available_uid)) {};

        if (hasPolicy(RuleEnginePolicy::InstantSave)) {
            if (!saveRules()) { throw std::runtime_error("[RuleEngine] Failed to save rules after adding a new rule."); }
        }
    }

    bool removeRuleById(id_type uid) {
        if (hasPolicy(RuleEnginePolicy::Readonly))
            throw std::runtime_error("[RuleEngine] Cannot remove rule from a readonly engine.");
        
        auto it = ruleset.find(uid);
        if (it == ruleset.end()) {
            return false;
        }
        ruleset.erase(it);

        // recycle its uid, so it can be used by future rules.
        if (uid < next_available_uid) {
            next_available_uid = uid;
        }

        if (hasPolicy(RuleEnginePolicy::InstantSave)) {
            if (!saveRules()) { throw std::runtime_error("[RuleEngine] Failed to save rules after removing a rule."); }
        }
        return true;
    }

#if __cpp_lib_generator > 202110L
    std::generator<rule_type&> listRules() {
        for (auto& [uid, rule] : ruleset) {
            co_yield rule;
        }
    }
#endif

    bool saveRules() const {
        // Readonly engine cannot be saved.
        if (hasPolicy(RuleEnginePolicy::Readonly))
            throw std::runtime_error("[RuleEngine] Cannot save rules from a readonly engine.");

        std::ofstream ofs(file_path, std::ios::binary);
        if (!ofs) {
            throw std::runtime_error("[RuleEngine] Failed to open file for writing: " + file_path.string());
        }

        EngineHeader header = {
            .version = 1,
            .rule_count = static_cast<uint32_t>(ruleset.size()),
            .next_available_uid = next_available_uid
        };

        #ifdef RE_USE_SCL2_BYTEARRAY
            std::bytearray data;
            // std::bytearray has no generic append for arbitrary structs;
            // write the header as raw bytes to match the REByteArray binary layout.
            data.append(reinterpret_cast<const std::byte*>(&header), sizeof(header));
        #else
            REByteArray data;
            data.append(header);
        #endif

        for (const auto& [uid, rule] : ruleset) {
            data.append(rule.dump());
        }

        #ifdef RE_USE_SCL2_BYTEARRAY
            data.writeRaw(ofs);
        #else
            ofs.write(reinterpret_cast<const char*>(data.data()), data.size());
        #endif

        if (!ofs) {
            throw std::runtime_error("[RuleEngine] Failed to write data to file: " + file_path.string());
        }

        return true;
    }

    struct EvaluateResult {
        bool matched;
        output_type output;
    };

    EvaluateResult evaluate(const input_type& input) const {
        for (const auto& [uid, rule] : ruleset) {
            if (rule.match(input)) {
                return {true, rule.evaluate(input)};
            }
        }
        return {false, output_type{}};
    }

    bool hasRuleById(id_type uid) const {
        return ruleset.find(uid) != ruleset.end();
    }

    rule_type& getRuleById(id_type uid) {
        auto it = ruleset.find(uid);
        if (it == ruleset.end()) {
            throw std::out_of_range("[RuleEngine] No rule found with the given uid.");
        }
        return it->second;
    }

    bool empty() const { return ruleset.empty(); }
    size_t size() const { return ruleset.size(); }

    void clear() { ruleset.clear(); }

private:
    bool hasPolicy(RuleEnginePolicy policy) const {
        return (engine_policy & policy) == policy;
    }

private:
    std::map<id_type, rule_type> ruleset;
    std::filesystem::path file_path;
    RuleEnginePolicy engine_policy;

    id_type next_available_uid = 0;
};