#pragma once

#include <cstddef>
#include <random>
#include <string>
#include <vector>

constexpr std::size_t kQuizSize = 5;

struct ServedQuestion {
    std::string id;
    std::string title;
    std::string category;
    std::string topic;
    std::string difficulty;
    std::string prompt;
    std::string code;
    std::vector<std::string> options;
};

struct SubmittedAnswer {
    std::string id;
    std::string selected;
};

struct GradedQuestion {
    std::string id;
    std::string selected;
    bool correct = false;
    std::string correctAnswer;
    std::string explanation;
};

struct GradeReport {
    int score = 0;
    std::vector<GradedQuestion> results;
};

std::mt19937_64 makeRandomEngine();

// 用随机优先级堆抽题；每道题的选项也会再次洗牌。
std::vector<ServedQuestion> drawQuestions(std::mt19937_64& engine, std::size_t count = kQuizSize);
std::vector<ServedQuestion> drawQuestions();

// 只接受恰好 5 道、题目不重复且选项合法的答案。
GradeReport gradeAnswers(const std::vector<SubmittedAnswer>& answers);
