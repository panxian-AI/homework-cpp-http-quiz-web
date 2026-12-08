#pragma once

#include <cstddef>
#include <string>
#include <vector>

struct Question {
    std::string id;
    std::string title;
    std::string category;
    std::string topic;
    std::string difficulty;
    std::string prompt;
    std::string code;
    std::vector<std::string> options;
    std::size_t correctIndex;
    std::string explanation;
};

const std::vector<Question>& questionBank();
