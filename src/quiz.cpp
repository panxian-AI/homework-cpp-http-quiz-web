#include "quiz.hpp"

#include <algorithm>
#include <chrono>
#include <queue>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "questions.hpp"

std::mt19937_64 makeRandomEngine() {
    std::random_device device;
    const auto now = std::chrono::high_resolution_clock::now().time_since_epoch().count();
    std::seed_seq seed{
        device(),
        device(),
        device(),
        device(),
        static_cast<unsigned int>(now),
        static_cast<unsigned int>(now >> 32),
    };
    return std::mt19937_64(seed);
}

std::vector<ServedQuestion> drawQuestions(std::mt19937_64& engine, std::size_t count) {
    const std::vector<Question> bank = allQuestions();

    if (count == 0 || count > bank.size()) {
        throw std::invalid_argument("抽题数量不合法。");
    }

    // 给每道题一个随机优先级，用最大堆取出优先级最高的 count 道题。
    // 这等价于一个均匀的随机子集，也保留了“抽题”这件事最直观的数据结构实现。
    std::uniform_real_distribution<double> randomPriority(0.0, 1.0);
    std::priority_queue<std::pair<double, std::size_t>> heap;
    for (std::size_t index = 0; index < bank.size(); ++index) {
        heap.emplace(randomPriority(engine), index);
    }

    std::vector<ServedQuestion> served;
    served.reserve(count);

    for (std::size_t i = 0; i < count; ++i) {
        const Question& question = bank.at(heap.top().second);
        heap.pop();

        ServedQuestion item{
            question.id,
            question.title,
            question.category,
            question.topic,
            question.difficulty,
            question.prompt,
            question.code,
            question.options,
        };

        std::shuffle(item.options.begin(), item.options.end(), engine);
        served.push_back(std::move(item));
    }

    return served;
}

std::vector<ServedQuestion> drawQuestions() {
    std::mt19937_64 engine = makeRandomEngine();
    return drawQuestions(engine);
}

GradeReport gradeAnswers(const std::vector<SubmittedAnswer>& answers) {
    if (answers.size() != kQuizSize) {
        throw std::invalid_argument("请提交 5 道题的答案。");
    }

    const std::vector<Question> bank = allQuestions();
    std::unordered_map<std::string, const Question*> byId;
    for (const Question& question : bank) {
        byId.emplace(question.id, &question);
    }

    std::unordered_set<std::string> seen;
    GradeReport report;
    report.results.reserve(kQuizSize);

    for (const SubmittedAnswer& answer : answers) {
        if (answer.id.empty() || answer.selected.empty()) {
            throw std::invalid_argument("每道题都需要包含题目 ID 和所选选项。");
        }

        if (!seen.insert(answer.id).second) {
            throw std::invalid_argument("同一道题不能重复提交。");
        }

        const auto found = byId.find(answer.id);
        if (found == byId.end()) {
            throw std::invalid_argument("提交的题目不存在。");
        }

        const Question& question = *found->second;
        if (std::find(question.options.begin(), question.options.end(), answer.selected) ==
            question.options.end()) {
            throw std::invalid_argument("提交的选项不属于该题。");
        }

        const std::string& correctAnswer = question.options.at(question.correctIndex);
        const bool correct = answer.selected == correctAnswer;

        report.results.push_back(GradedQuestion{
            question.id,
            answer.selected,
            correct,
            correctAnswer,
            question.explanation,
        });

        if (correct) {
            ++report.score;
        }
    }

    return report;
}
