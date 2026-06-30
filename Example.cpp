/*
    This is an example of how to use the Rule Engine template,
    especially the REByteArray class for rule I/O.

*/

#include "RuleEngine.hpp"

#include <regex>
#include <iostream>

class MyRule : public Basic_RERule<std::string, std::string, uint32_t> {
public:

    // Here is how you match your rule. You can do anything you want here.
    // Return true if matched, and evaulation process stop here.
    virtual bool match(const std::string& input) const override {
        return std::regex_match(input, compiled_pattern);
    }

    virtual std::string evaluate(const std::string& input) const override {
        // For this example, we just return the input as output.
        // You can do more complex processing here based on your needs.
        return input;
    }

    // REByteArray features a streamed reading function.
    // You should not touch the read pointer. Just use the buildin read() class functions,
    // and you're all set.
    virtual bool read(const REByteArray& data) override {
        pattern = data.readString();
        compiled_pattern = std::regex(pattern);

        // return false if anything goes wrong, and the engine will ignore this specific rule.
        // If you believe the database is corrupted and can not be used, throw an exception instead.
        return true; 
    }

    virtual REByteArray dump() const override {
        REByteArray data;
        data.append(pattern);
        return data;
    }

    // It is recommended to store your own content in private members.
    // You can freely add your own members and functions based on your needs,
    // like the compiled_pattern here. It will not be saved, but it can be used for better performance.
private:
    std::string pattern = "";
    std::regex compiled_pattern; // do a pre-compile for better performance.

};


using MyRuleEngine = Basic_RuleEngine<MyRule>;

int main() {

    MyRuleEngine engine("rules.db");

    std::string input;
    std::getline(std::cin, input);

    auto result = engine.evaluate(input);

    if (result.matched) {
        std::cout << "Matched! Output: " << result.output << std::endl;

        // OutputType is kind of flexible. You can do anything you want with it.
    } else {
        std::cout << "No match found." << std::endl;

        // You can execute some default action here if no rules matched.
    }

    return 0;
}