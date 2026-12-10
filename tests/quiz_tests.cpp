#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "../src/questions.hpp"
#include "../src/quiz.hpp"

namespace {

int failures = 0;

void check(bool condition, const std::string& message) {
    if (!condition) {
        ++failures;
        std::cerr << "[FAIL] " << message << '\n';
    }
}

template <typename Callable>
void checkThrowsInvalidArgument(Callable&& callable, const std::string& message) {
    try {
        callable();
        ++failures;
        std::cerr << "[FAIL] " << message << "（没有抛出异常）\n";
    } catch (const std::invalid_argument&) {
        // 期望中的参数错误。
    } catch (const std::exception& error) {
        ++failures;
        std::cerr << "[FAIL] " << message << "（抛出了意外异常：" << error.what() << "）\n";
    }
}

std::vector<SubmittedAnswer> correctAnswersFor(const std::vector<ServedQuestion>& quiz) {
    std::unordered_map<std::string, const Question*> byId;
    for (const Question& question : questionBank()) {
        byId.emplace(question.id, &question);
    }

    std::vector<SubmittedAnswer> answers;
    answers.reserve(quiz.size());
    for (const ServedQuestion& served : quiz) {
        const Question& source = *byId.at(served.id);
        answers.push_back(SubmittedAnswer{served.id, source.options.at(source.correctIndex)});
    }
    return answers;
}

void testQuestionBank() {
    const std::vector<Question>& bank = questionBank();
    check(bank.size() == 19, "内置题库应包含 19 道题");
    check(questionBank().size() == bank.size(), "题库应保持稳定");

    std::unordered_set<std::string> ids;
    for (const Question& question : bank) {
        check(!question.id.empty(), "题目 id 不能为空");
        check(ids.insert(question.id).second, "题目 id 不能重复：" + question.id);
        check(!question.title.empty(), "题干标题不能为空");
        check(!question.prompt.empty(), "题干内容不能为空");
        check(!question.explanation.empty(), "解析不能为空");
        check(question.options.size() == 4, "每道题应有 4 个选项：" + question.id);
        check(question.correctIndex < question.options.size(), "正确答案下标越界：" + question.id);

        std::unordered_set<std::string> options(question.options.begin(), question.options.end());
        check(options.size() == question.options.size(), "选项不能重复：" + question.id);
    }
}

void testDrawQuestions() {
    std::mt19937_64 engine(20261208);

    for (int round = 0; round < 20; ++round) {
        const std::vector<ServedQuestion> quiz = drawQuestions(engine);
        check(quiz.size() == kQuizSize, "每轮应抽取 5 道题");

        std::unordered_set<std::string> ids;
        for (const ServedQuestion& question : quiz) {
            check(ids.insert(question.id).second, "同一轮不能出现重复题目：" + question.id);

            const std::vector<Question> sourceBank = allQuestions();
            const auto source = std::find_if(
                sourceBank.begin(),
                sourceBank.end(),
                [&](const Question& item) { return item.id == question.id; });
            check(source != sourceBank.end(), "抽到了不存在的题目：" + question.id);
            if (source == sourceBank.end()) {
                continue;
            }

            std::vector<std::string> expectedOptions = source->options;
            std::vector<std::string> actualOptions = question.options;
            std::sort(expectedOptions.begin(), expectedOptions.end());
            std::sort(actualOptions.begin(), actualOptions.end());
            check(actualOptions == expectedOptions, "选项集合不应在抽题时丢失：" + question.id);
        }
    }

    checkThrowsInvalidArgument(
        [&]() { drawQuestions(engine, 0); },
        "抽题数量为 0 时应被拒绝");
    checkThrowsInvalidArgument(
        [&]() { drawQuestions(engine, allQuestions().size() + 1); },
        "抽题数量超过题库时应被拒绝");
}

void testGrading() {
    std::mt19937_64 engine(42);
    const std::vector<ServedQuestion> quiz = drawQuestions(engine);
    const std::vector<SubmittedAnswer> correct = correctAnswersFor(quiz);

    const GradeReport fullScore = gradeAnswers(correct);
    check(fullScore.score == 5, "全部答对应得 5 分");
    check(fullScore.results.size() == kQuizSize, "判分结果应包含 5 道题");
    check(
        std::all_of(fullScore.results.begin(), fullScore.results.end(), [](const GradedQuestion& item) {
            return item.correct && !item.correctAnswer.empty() && !item.explanation.empty();
        }),
        "满分结果应包含正确答案与解析");

    std::unordered_map<std::string, const Question*> byId;
    for (const Question& question : questionBank()) {
        byId.emplace(question.id, &question);
    }

    std::vector<SubmittedAnswer> wrong = correct;
    int expectedCorrect = 0;
    for (std::size_t index = 0; index < wrong.size(); ++index) {
        const Question& source = *byId.at(wrong[index].id);
        const std::string& correctAnswer = source.options.at(source.correctIndex);
        for (const std::string& option : source.options) {
            if (option != correctAnswer) {
                wrong[index].selected = option;
                break;
            }
        }
    }

    const GradeReport zeroScore = gradeAnswers(wrong);
    check(zeroScore.score == expectedCorrect, "全错时应得 0 分");
    check(
        std::all_of(zeroScore.results.begin(), zeroScore.results.end(), [](const GradedQuestion& item) {
            return !item.correct;
        }),
        "全错结果中的每题都应为错误");
}

void testInvalidSubmissions() {
    std::mt19937_64 engine(7);
    const std::vector<ServedQuestion> quiz = drawQuestions(engine);
    const std::vector<SubmittedAnswer> valid = correctAnswersFor(quiz);

    checkThrowsInvalidArgument(
        [&]() { gradeAnswers({}); },
        "空答案应被拒绝");

    checkThrowsInvalidArgument(
        [&]() {
            std::vector<SubmittedAnswer> tooFew(valid.begin(), valid.begin() + 4);
            gradeAnswers(tooFew);
        },
        "少于 5 道答案应被拒绝");

    checkThrowsInvalidArgument(
        [&]() {
            std::vector<SubmittedAnswer> duplicated = valid;
            duplicated.back().id = duplicated.front().id;
            gradeAnswers(duplicated);
        },
        "重复题目应被拒绝");

    checkThrowsInvalidArgument(
        [&]() {
            std::vector<SubmittedAnswer> unknown = valid;
            unknown.front().id = "question-that-does-not-exist";
            gradeAnswers(unknown);
        },
        "不存在的题目应被拒绝");

    checkThrowsInvalidArgument(
        [&]() {
            std::vector<SubmittedAnswer> invalid = valid;
            invalid.front().selected = "不存在的选项";
            gradeAnswers(invalid);
        },
        "不属于该题的选项应被拒绝");
}

}  // namespace

int main() {
    testQuestionBank();
    testDrawQuestions();
    testGrading();
    testInvalidSubmissions();

    if (failures != 0) {
        std::cerr << failures << " 项 C++ 测试未通过。\n";
        return 1;
    }

    std::cout << "All C++ quiz tests passed.\n";
    return 0;
}
