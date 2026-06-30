/*
    A more complex example of using the RuleEngine.

    This example shows how flexible the RuleEngine actually is,
    and how complex the extension can be.
    It is adapted from my AutoSudo's program matching module.

    I'm actually kind of proud of this design, it is complex but still
    well organized and easy to understand.
    It is also still very flexible.

*/

#include "RuleEngine.hpp"

#include <regex>
#include <filesystem>
#include <string>

#include <iostream>

namespace fs = std::filesystem;
// wstringlist was a type in SharedCppLib2, but currently just replace with an vector.
using wstringlist = std::vector<std::wstring>;

enum class MyRuleAction : uint8_t {
    Discard = 0,    // Always deny
    Rule = 1,       // Apply rule-based approval
    UserConfirmation = 2,  // Always request user confirmation.
    Lenient = 3,    // Automatically approve most of the safe requests, deny only the obviously dangerous ones.
    Bypass = 4,     // Automatically approve all requests (really dangerous)
};

enum class EvalResultId : uint8_t {
    Deny = 0, Approve = 1, RequestUserConfirmation = 2
};

enum class PermissionLevel : uint8_t {
    User = 0,
    Admin = 1,
    System = 2,
    TrustedInstaller = 3
};

struct EvalRequest {
    fs::path executablePath;
    fs::path startupDirectory;
    wstringlist arguments;
    PermissionLevel requestedPermLevel;

    unsigned long session_id;
    unsigned long user_sid;
};

struct EvalResult {
    EvalResultId result;
    PermissionLevel allowUpTo;
    std::optional<std::string> reason;
};

class MyRule : public Basic_RERule<EvalRequest, EvalResult, uint32_t> {
public:

    // Of course you can store multiple keys.
    // You can even have dynamic keys that don't always exist. Just make sure
    // you load and save them correctly in the read and dump functions.
    // However, I don't suggest that since it's easy to go wrong.

    enum class Type : uint16_t {
        Constant = 1, // A constant rule that always returns the same result. (Not quite useful)
        DirectoryRule = 2, // Decide based on the directory of the executable.
        FullPathRule = 3, // Decide based on the full path of the executable.
        ExecutableNameRule = 4, // Decide based on the file name of the executable.
        StartupDirectoryRule = 5, // Decide based on the startup directory of the process.
        SidRule = 6, // Decide based on the user SID. (not implemented)
        SessionRule = 7, // Decide based on the session id. (not implemented)
        ParameterRule = 8, // Decide based on the parameters of the process. (not implemented)
        ParametersRule = 9, // Decide based on the parameters of the process. (not implemented)
        // EnvironmentVariableRule = 10, // Decide based on the environment variables of the process. (removed from plan)
        CustomScriptRule = 11, // Decide based on the result of a custom lua script. (not implemented)
        DateRule = 12, // Decide based on the current date and time.
        TimeRule = 13, // Decide based on the current time.
        DateTimeRule = 14, // Decide based on the current date and time.
        FileTimeRule = 15, // Decide based on the last modified time of the executable.
        HashRule = 16, // Decide based on the hash of the executable.
        // VoteRule = 17, // This rule does not decide the result directly, but decide based on the score calculated by other rules.
        DigitalSignatureRule = 18, // Decide based on the digital signature of the executable.
    };

    enum class EType : uint8_t {
        Equal = 0, NotEqual = 1,
        Contains = 2, NotContains = 3,
        BeginWith = 4, NotBeginWith = 5,
        EndWith = 6, NotEndWith = 7,
        RegexMatch = 8, RegexNotMatch = 9,

        Greater = 10, GreaterEqual = 11, Less = 12, LessEqual = 13, // For numeric types only

        NoneMatches = 20, AllMatches = 21, AnyMatches = 22,  // For multiple-keys rules only, which only accepts regex.
    };

    enum class Action : uint32_t {
        Approve = 1,
        Deny = 2,
        Bypass = 3, // Ignore this rule, useful when you want to temporarily disable a rule without deleting it.
        // This is the one thing that the engine sadly doesn't support.
        // VoteUp = 4, // This rule will add a score to the final decision
        // VoteDown = 5, // This rule will subtract a score from the final decision
        RequestConfirmation = 6
    };

    // In this example, we have multiple types of rules.
    // And we can match the rules based on different entries of the request.
    virtual bool match(const EvalRequest& request) const override {
        switch(type) {
        case Type::Constant:                return true; // Always matches
        case Type::DirectoryRule:           return __str_e_match(request.executablePath.parent_path().string());
        case Type::FullPathRule:            return __str_e_match(request.executablePath.string());
        case Type::ExecutableNameRule:      return __str_e_match(request.executablePath.filename().string());
        case Type::StartupDirectoryRule:    return __str_e_match(request.startupDirectory.string());
        case Type::HashRule:                return __hash_fs_match(request.executablePath);
        case Type::SidRule:                 return false;
        case Type::SessionRule:             return false;
        case Type::ParameterRule:           return false;
        case Type::ParametersRule:          return false;
        // case Type::EnvironmentVariableRule: // Removed support
        case Type::CustomScriptRule:        return __time_match();
        case Type::DateRule:                return __time_match();
        case Type::TimeRule:                return __time_match();
        case Type::DateTimeRule:            return __time_match();
        case Type::FileTimeRule:            return __filetime_match(request.executablePath);
        case Type::DigitalSignatureRule:    return __digsig_match(request.executablePath);
        default:
            throw std::logic_error("Unknown rule type");
        }
    }

    // This function will only be executed when the rule is matched.
    // It is safe to do some heavy work here and it won't affect the overall performance too much.
    // So you can further look into the request and decide the result based on that.
    // However, it is not possible to change the decision of the engine once entered
    // this function.
    virtual EvalResult evaluate(const EvalRequest& input) const override {
        return EvalResult{
            .result = (action == Action::Approve || action == Action::RequestConfirmation) ? EvalResultId::Approve : EvalResultId::Deny,
            .allowUpTo = allowUpTo,
            .reason = std::nullopt
        };
    }

    // REByteArray features a streamed reading function.
    // You should not touch the read pointer. Just use the buildin read() class functions,
    // and you're all set.
    virtual bool read(const REByteArray& data) override {

        // Yes, you can directly store enum values in this way.
        // It is simple, convinient but still safe, as long as you use the right type.
        type = data.read<Type>();
        etype = data.read<EType>();
        action = data.read<Action>();
        allowUpTo = data.read<PermissionLevel>();
        uid = data.read<uint32_t>();
        size_t payloadSize = data.read<size_t>();
        payload = data.readBytes(payloadSize);

        // return false if anything goes wrong, and the engine will ignore this specific rule.
        // If you believe the database is corrupted and can not be used, throw an exception instead.
        return true; 
    }

    virtual REByteArray dump() const override {
        REByteArray data;

        data.append(type);
        data.append(etype);
        data.append(action);
        data.append(allowUpTo);
        data.append(uid);

        data.append(payload.size());
        data.append(payload);

        return data;
    }

private:
    // generic match (handles EType for string-type rules)
    bool __str_e_match(const std::string& str) const {
        switch(etype) {
        case EType::Equal:
            return str == payload.toString();
        case EType::NotEqual:
            return str != payload.toString();
        case EType::Contains:
            return str.find(payload.toString()) != std::string::npos;
        case EType::NotContains:
            return str.find(payload.toString()) == std::string::npos;
        case EType::BeginWith:
            return str.rfind(payload.toString(), 0) == 0;
        case EType::NotBeginWith:
            return str.rfind(payload.toString(), 0) != 0;
        case EType::EndWith: {
            if(str.size() < payload.size()) return false;
            return str.compare(str.size() - payload.size(), payload.size(), payload.toString()) == 0;
        }
        case EType::NotEndWith: {
            if(str.size() < payload.size()) return true;
            return str.compare(str.size() - payload.size(), payload.size(), payload.toString()) != 0;
        }
        case EType::RegexMatch:
            return __regex_match(str);
        case EType::RegexNotMatch:
            return !__regex_match(str);
        default:
            throw std::logic_error("__str_e_match called with non-string etype");
        }
    }

    // generic match for numeric-type rules
    bool __val_e_match(int val) const {
        int pval = payload.as<int>();
        switch(etype) {
        case EType::Greater:
            return val > pval;
        case EType::GreaterEqual:
            return val >= pval;
        case EType::Less:
            return val < pval;
        case EType::LessEqual:
            return val <= pval;
        case EType::Equal: // Reused
            return val == pval;
        case EType::NotEqual:
            return val != pval;
        default:
            throw std::logic_error("__val_e_match called with non-numeric etype");
        }
    }

    bool __regex_match(const std::string& str) const {
        // it's not good to compile the regex every time when matching.
        if (!compiled_pattern.has_value()) { // uninitialized regex, we can compile it now.
            try {
                compiled_pattern = std::regex(payload.toString());
            } catch(const std::regex_error& e) {
                return false; // treat invalid regex as non-match, instead of throwing an exception and fail the whole evaluation.
            }
        }

        if(etype == EType::RegexMatch) {
            return std::regex_match(str, compiled_pattern.value());
        } else if(etype == EType::RegexNotMatch) {
            return !std::regex_match(str, compiled_pattern.value());
        } else {
            throw std::logic_error("__regex_match called with non-regex etype"); // fail the top-level evaluation.
        }
    }

    // Note: we don't have the required infrastructure to calculate the hash here,
    // so it is commented out.
    bool __hash_fs_match(const fs::path& path) const {
        // If the file doesn't exist, we can't say it matches the hash.
        if(!fs::exists(path)) return false;
    
        // std::ifstream ifs(path, std::ios::binary);
        // if(!ifs.is_open()) return false;
        // std::bytearray content;
        // if(!content.readAllFromStream(ifs)) return false;
        // std::bytearray actualSha = scl2::sha256::hash(content);
        // return actualSha == payload;
        return false;
    }

    bool __time_match() const {
        // For simplicity, we just return false here.
        // You can implement this function based on your needs.
        return false;
    }

    bool __filetime_match(const fs::path& path) const {
        return false;
    }

    // If the file is digitally signed and the signature is valid. Has no payload.
    bool __digsig_match(const fs::path& path) const {
        return false;
    }

    Type type;
    EType etype;
    Action action; // If matched, the action is taken.
    PermissionLevel allowUpTo; // The permission level that this rule can approve up to. Only meaningful when action is Approve or RequestConfirmation.

    // It is also convenient to just use a bytearray as payload,
    // Since it is easy to be compiled into anything.
    REByteArray payload;

    mutable std::optional<std::regex> compiled_pattern; // For regex rules, we can compile the pattern when loading the rule, and just use the compiled regex for matching, which is much faster.
};


using MyRuleEngine = Basic_RuleEngine<MyRule>;

int main() {

    MyRuleEngine engine;

    // engine.loadFrom("rules.db");

    EvalRequest request{
        .executablePath = "C:\\Windows\\System32\\notepad.exe",
        .startupDirectory = "C:\\Windows\\System32",
        .arguments = {L"-arg1", L"-arg2"},
        .requestedPermLevel = PermissionLevel::Admin,
        .session_id = 12345,
        .user_sid = 67890
    };

    MyRuleEngine::EvaluateResult result = engine.evaluate(request);

    std::cout << "Matched: " << result.matched << std::endl;
    if(result.matched) {
        std::cout << "Result: " << static_cast<int>(result.output.result) << std::endl;
        std::cout << "Allow up to: " << static_cast<int>(result.output.allowUpTo) << std::endl;
        if(result.output.reason.has_value()) {
            std::cout << "Reason: " << result.output.reason.value() << std::endl;
        }
    }
    
    return 0;
}