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

// 内置固定题库（编译期常量，测试与基线以此为准）。
const std::vector<Question>& questionBank();

// 内置题库 + 已入库的 AI 题目，抽题与判分都用它。
std::vector<Question> allQuestions();

// AI 题目持久化：追加 / 删除，写入 data/ai-questions.json，返回是否成功。
bool addAiQuestion(const Question& question);
bool removeAiQuestion(const std::string& id);

// 解析一道题的 JSON 对象文本，成功返回 true。
bool parseQuestionJson(const std::string& text, Question& question);
