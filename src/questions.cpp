#include "questions.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unordered_set>
#include <utility>

namespace fs = std::filesystem;

namespace {

// AI 题库存储路径：程序工作目录下的 data/ai-questions.json。
fs::path aiStorePath() {
    return fs::current_path() / "data" / "ai-questions.json";
}

std::string jsonEscape(const std::string& value) {
    std::ostringstream out;
    static const char* hex = "0123456789abcdef";
    for (unsigned char c : value) {
        switch (c) {
            case '"': out << "\\\""; break;
            case '\\': out << "\\\\"; break;
            case '\b': out << "\\b"; break;
            case '\f': out << "\\f"; break;
            case '\n': out << "\\n"; break;
            case '\r': out << "\\r"; break;
            case '\t': out << "\\t"; break;
            default:
                if (c < 0x20) {
                    out << "\\u00" << hex[(c >> 4) & 0x0f] << hex[c & 0x0f];
                } else {
                    out << static_cast<char>(c);
                }
        }
    }
    return out.str();
}

void appendUtf8(std::string& out, std::uint32_t codePoint) {
    if (codePoint <= 0x7f) {
        out += static_cast<char>(codePoint);
    } else if (codePoint <= 0x7ff) {
        out += static_cast<char>(0xc0 | (codePoint >> 6));
        out += static_cast<char>(0x80 | (codePoint & 0x3f));
    } else if (codePoint <= 0xffff) {
        out += static_cast<char>(0xe0 | (codePoint >> 12));
        out += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3f));
        out += static_cast<char>(0x80 | (codePoint & 0x3f));
    } else {
        out += static_cast<char>(0xf0 | (codePoint >> 18));
        out += static_cast<char>(0x80 | ((codePoint >> 12) & 0x3f));
        out += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3f));
        out += static_cast<char>(0x80 | (codePoint & 0x3f));
    }
}

// 只解析本项目 AI 题库所需的最小 JSON 子集：对象数组 + 字符串 / 数字 / 字符串数组。
class MiniJson {
public:
    explicit MiniJson(const std::string& text) : text_(text) {}

    Question parseOne() {
        skipWhitespace();
        return parseQuestion();
    }

    std::vector<Question> parseQuestions() {
        skipWhitespace();
        std::vector<Question> result;
        if (!eat('[')) {
            return result;
        }
        skipWhitespace();
        if (eat(']')) {
            return result;
        }
        while (true) {
            result.push_back(parseQuestion());
            skipWhitespace();
            if (eat(']')) {
                break;
            }
            if (!eat(',')) {
                break;
            }
            skipWhitespace();
        }
        return result;
    }

private:
    const std::string& text_;
    std::size_t pos_ = 0;

    void skipWhitespace() {
        while (pos_ < text_.size() &&
               std::isspace(static_cast<unsigned char>(text_[pos_]))) {
            ++pos_;
        }
    }

    bool eat(char c) {
        skipWhitespace();
        if (pos_ < text_.size() && text_[pos_] == c) {
            ++pos_;
            return true;
        }
        return false;
    }

    std::uint32_t parseHex4() {
        std::uint32_t value = 0;
        for (int i = 0; i < 4 && pos_ < text_.size(); ++i) {
            char c = text_[pos_++];
            value <<= 4;
            if (c >= '0' && c <= '9') {
                value += static_cast<std::uint32_t>(c - '0');
            } else if (c >= 'a' && c <= 'f') {
                value += static_cast<std::uint32_t>(c - 'a' + 10);
            } else if (c >= 'A' && c <= 'F') {
                value += static_cast<std::uint32_t>(c - 'A' + 10);
            }
        }
        return value;
    }

    std::string parseString() {
        std::string out;
        if (!eat('"')) {
            return out;
        }
        while (pos_ < text_.size()) {
            char c = text_[pos_++];
            if (c == '"') {
                break;
            }
            if (c != '\\') {
                out += c;
                continue;
            }
            if (pos_ >= text_.size()) {
                break;
            }
            char esc = text_[pos_++];
            switch (esc) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': {
                    std::uint32_t cp = parseHex4();
                    if (cp >= 0xd800 && cp <= 0xdbff && pos_ + 1 < text_.size() &&
                        text_[pos_] == '\\' && text_[pos_ + 1] == 'u') {
                        pos_ += 2;
                        std::uint32_t low = parseHex4();
                        if (low >= 0xdc00 && low <= 0xdfff) {
                            cp = 0x10000 + ((cp - 0xd800) << 10) + (low - 0xdc00);
                        }
                    }
                    appendUtf8(out, cp);
                    break;
                }
                default: out += esc; break;
            }
        }
        return out;
    }

    long long parseNumber() {
        skipWhitespace();
        long long value = 0;
        bool negative = false;
        if (pos_ < text_.size() && (text_[pos_] == '-' || text_[pos_] == '+')) {
            negative = text_[pos_] == '-';
            ++pos_;
        }
        while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_]))) {
            value = value * 10 + (text_[pos_] - '0');
            ++pos_;
        }
        return negative ? -value : value;
    }

    void skipValue() {
        skipWhitespace();
        if (pos_ >= text_.size()) {
            return;
        }
        char c = text_[pos_];
        if (c == '"') {
            parseString();
        } else if (c == '{' || c == '[') {
            char open = c;
            char close = open == '{' ? '}' : ']';
            ++pos_;
            int depth = 1;
            while (pos_ < text_.size() && depth > 0) {
                char ch = text_[pos_++];
                if (ch == '"') {
                    --pos_;
                    parseString();
                } else if (ch == open) {
                    ++depth;
                } else if (ch == close) {
                    --depth;
                }
            }
        } else {
            while (pos_ < text_.size() && text_[pos_] != ',' &&
                   text_[pos_] != '}' && text_[pos_] != ']') {
                ++pos_;
            }
        }
    }

    Question parseQuestion() {
        Question q;
        if (!eat('{')) {
            return q;
        }
        skipWhitespace();
        if (eat('}')) {
            return q;
        }
        while (true) {
            std::string key = parseString();
            eat(':');
            if (key == "options") {
                skipWhitespace();
                if (eat('[')) {
                    skipWhitespace();
                    if (!eat(']')) {
                        while (true) {
                            q.options.push_back(parseString());
                            skipWhitespace();
                            if (eat(']')) {
                                break;
                            }
                            eat(',');
                            skipWhitespace();
                        }
                    }
                }
            } else if (key == "correctIndex") {
                long long value = parseNumber();
                q.correctIndex = value < 0 ? 0 : static_cast<std::size_t>(value);
            } else if (key == "id") {
                q.id = parseString();
            } else if (key == "title") {
                q.title = parseString();
            } else if (key == "category") {
                q.category = parseString();
            } else if (key == "topic") {
                q.topic = parseString();
            } else if (key == "difficulty") {
                q.difficulty = parseString();
            } else if (key == "prompt") {
                q.prompt = parseString();
            } else if (key == "code") {
                q.code = parseString();
            } else if (key == "explanation") {
                q.explanation = parseString();
            } else {
                skipValue();
            }
            skipWhitespace();
            if (eat('}')) {
                break;
            }
            eat(',');
            skipWhitespace();
        }
        return q;
    }
};

std::vector<Question> loadAiQuestions() {
    std::ifstream input(aiStorePath(), std::ios::binary);
    if (!input) {
        return {};
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    const std::string text = buffer.str();
    if (text.empty()) {
        return {};
    }
    try {
        return MiniJson(text).parseQuestions();
    } catch (...) {
        return {};
    }
}

bool saveAiQuestions(const std::vector<Question>& questions) {
    const fs::path path = aiStorePath();
    std::error_code error;
    fs::create_directories(path.parent_path(), error);
    if (error) {
        return false;
    }
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output) {
        return false;
    }
    output << "[\n";
    for (std::size_t i = 0; i < questions.size(); ++i) {
        const Question& q = questions[i];
        output << "  {\"id\":\"" << jsonEscape(q.id)
               << "\",\"title\":\"" << jsonEscape(q.title)
               << "\",\"category\":\"" << jsonEscape(q.category)
               << "\",\"topic\":\"" << jsonEscape(q.topic)
               << "\",\"difficulty\":\"" << jsonEscape(q.difficulty)
               << "\",\"prompt\":\"" << jsonEscape(q.prompt)
               << "\",\"code\":\"" << jsonEscape(q.code)
               << "\",\"options\":[";
        for (std::size_t j = 0; j < q.options.size(); ++j) {
            if (j != 0) {
                output << ',';
            }
            output << '"' << jsonEscape(q.options[j]) << '"';
        }
        output << "],\"correctIndex\":" << q.correctIndex
               << ",\"explanation\":\"" << jsonEscape(q.explanation) << "\"}";
        output << (i + 1 == questions.size() ? "\n" : ",\n");
    }
    output << "]\n";
    return static_cast<bool>(output);
}

bool isValidQuestion(const Question& q) {
    if (q.id.empty() || q.title.empty() || q.prompt.empty() || q.explanation.empty()) {
        return false;
    }
    if (q.options.size() != 4 || q.correctIndex >= q.options.size()) {
        return false;
    }
    std::unordered_set<std::string> seen;
    for (const std::string& option : q.options) {
        if (option.empty() || !seen.insert(option).second) {
            return false;
        }
    }
    return true;
}

}  // namespace

std::vector<Question> allQuestions() {
    std::vector<Question> result = questionBank();
    const std::vector<Question> ai = loadAiQuestions();

    std::unordered_set<std::string> ids;
    for (const Question& q : result) {
        ids.insert(q.id);
    }
    for (const Question& q : ai) {
        if (ids.insert(q.id).second) {
            result.push_back(q);
        }
    }
    return result;
}

bool addAiQuestion(const Question& question) {
    if (!isValidQuestion(question)) {
        return false;
    }
    std::vector<Question> stored = loadAiQuestions();
    for (const Question& q : questionBank()) {
        if (q.id == question.id) {
            return false;
        }
    }
    for (const Question& q : stored) {
        if (q.id == question.id) {
            return false;
        }
    }
    stored.push_back(question);
    return saveAiQuestions(stored);
}

bool parseQuestionJson(const std::string& text, Question& question) {
    try {
        Question parsed = MiniJson(text).parseOne();
        if (parsed.id.empty() || parsed.options.empty()) {
            return false;
        }
        question = std::move(parsed);
        return true;
    } catch (...) {
        return false;
    }
}

bool removeAiQuestion(const std::string& id) {
    std::vector<Question> stored = loadAiQuestions();
    const auto before = stored.size();
    stored.erase(
        std::remove_if(stored.begin(), stored.end(),
                       [&id](const Question& q) { return q.id == id; }),
        stored.end());
    if (stored.size() == before) {
        return false;
    }
    return saveAiQuestions(stored);
}

const std::vector<Question>& questionBank() {
    static const std::vector<Question> questions = {
        {
            "two-sum",
            "两数之和",
            "算法基础",
            "哈希表",
            "入门",
            "给定整数数组 nums = [2, 7, 11, 15] 和目标值 target = 9，请找出和为目标值的两个整数，并返回它们的下标。",
            "nums = [2, 7, 11, 15]\ntarget = 9",
            {"[0, 1]", "[1, 2]", "[0, 3]", "[2, 3]"},
            0,
            "2 + 7 = 9，对应下标 0 和 1。一次遍历时可以用哈希表记录“数值 → 下标”，查找 target - nums[i] 是否已经出现，把时间复杂度从 O(n²) 降到 O(n)。",
        },
        {
            "palindrome-number",
            "回文数",
            "算法基础",
            "数学",
            "入门",
            "回文数是指正着读和倒着读都一样的整数。下列整数中，哪一个是回文数？",
            "",
            {"1231", "1221", "1201", "1121"},
            1,
            "1221 正序和逆序都是 1221。其余数字倒序后与原数不同。负数带有负号，通常不被视为回文数。",
        },
        {
            "valid-parentheses",
            "有效的括号",
            "算法基础",
            "栈",
            "简单",
            "括号匹配要求每个左括号都按正确的嵌套顺序闭合。下列哪个括号字符串是有效的？",
            "",
            {"(]", "([)]", "{[]}", "(()"},
            2,
            "{[]} 的括号按正确顺序嵌套。([)] 出现了交叉嵌套，(() 缺少右括号，而 (] 的括号类型不匹配。用栈记录左括号，遇到右括号时检查栈顶即可。",
        },
        {
            "binary-search-prerequisite",
            "二分查找的前提",
            "算法基础",
            "查找",
            "入门",
            "使用二分查找（Binary Search）前，数组通常需要满足什么条件？",
            "",
            {"数组已按大小有序", "数组元素互不相同", "数组长度必须是偶数", "数组只能存储整数"},
            0,
            "二分查找每次根据中间元素缩小一半搜索范围，因此要求数据有序（通常是升序），时间复杂度为 O(log n)。元素是否重复并不妨碍基本的二分查找。",
        },
        {
            "climbing-stairs",
            "爬楼梯",
            "算法基础",
            "动态规划",
            "简单",
            "假设你正在爬楼梯，每次可以爬 1 阶或 2 阶。爬到第 4 阶共有多少种不同的方法？",
            "",
            {"3", "4", "5", "6"},
            2,
            "f(1) = 1，f(2) = 2，之后 f(n) = f(n - 1) + f(n - 2)。所以 f(3) = 3，f(4) = 5。这是最经典的动态规划 / 斐波那契入门题。",
        },
        {
            "maximum-subarray",
            "最大子数组和",
            "算法基础",
            "贪心 / 动态规划",
            "简单",
            "给定数组 [-2, 1, -3, 4, -1, 2, 1, -5, 4]，请找出和最大的连续子数组，其最大和是多少？",
            "[-2, 1, -3, 4, -1, 2, 1, -5, 4]",
            {"5", "6", "7", "4"},
            1,
            "连续子数组 [4, -1, 2, 1] 的和是 6，这是最大和。Kadane 算法在遍历时维护“以当前元素结尾的最大和”，整体复杂度为 O(n)。",
        },
        {
            "move-zeroes",
            "移动零",
            "算法基础",
            "双指针",
            "简单",
            "把数组中的所有 0 移到末尾，同时保持非零元素的相对顺序。数组 [0, 1, 0, 3, 12] 移动后的结果是？",
            "[0, 1, 0, 3, 12]",
            {"[1, 3, 12, 0, 0]", "[0, 0, 1, 3, 12]", "[1, 0, 3, 12, 0]", "[0, 1, 3, 12, 0]"},
            0,
            "非零元素 1、3、12 的相对顺序保持不变，全部前移后得到 [1, 3, 12]，再把两个 0 放到末尾。双指针可以在一次遍历中完成。",
        },
        {
            "quick-sort-complexity",
            "排序的时间复杂度",
            "算法基础",
            "排序",
            "入门",
            "快速排序（Quick Sort）的平均时间复杂度是多少？",
            "",
            {"O(n)", "O(log n)", "O(n log n)", "O(n²)"},
            2,
            "快速排序平均每次把区间大致分成两半，递归深度约为 log n，每层扫描 O(n)，因此平均复杂度是 O(n log n)。最坏情况下分区极不均衡，会退化到 O(n²)。",
        },
        {
            "linked-list-access",
            "链表的访问",
            "算法基础",
            "链表",
            "入门",
            "在一个单链表中访问第 k 个节点（从 0 开始计数），通常需要的时间复杂度是？",
            "",
            {"O(1)", "O(k)", "O(log k)", "O(n log n)"},
            1,
            "链表节点在内存中不保证连续，不能像数组那样用下标直接定位，只能从头节点沿着 next 指针逐个向后走。因此访问第 k 个节点需要 O(k)，也可以写作 O(n)。",
        },
        {
            "vector-push-back",
            "向 vector 添加元素",
            "C++ 通识",
            "STL",
            "入门",
            "对于 std::vector<int> v，要向末尾添加一个元素，通常使用哪个成员函数？",
            "std::vector<int> v;",
            {"v.push_back(x)", "v.append(x)", "v.add(x)", "v.insert_back(x)"},
            0,
            "std::vector 使用 push_back 在尾部追加元素，例如 v.push_back(3)。append 是 std::string 的成员函数，其余写法不是 vector 的标准接口。",
        },
        {
            "iostream-header",
            "输入输出头文件",
            "C++ 通识",
            "标准库",
            "入门",
            "在 C++ 中，#include <iostream> 主要用于引入什么？",
            "#include <iostream>",
            {"标准输入输出流", "常用算法函数", "动态数组容器", "字符串处理工具"},
            0,
            "<iostream> 提供 std::cin、std::cout、std::cerr 等标准输入输出流对象，是 C++ 最基础的头文件之一。",
        },
        {
            "integer-division",
            "整数除法",
            "C++ 通识",
            "基本运算",
            "入门",
            "在 C++ 中，表达式 7 / 2 的值是多少？",
            "int result = 7 / 2;",
            {"2", "3", "3.5", "4"},
            1,
            "两个 int 相除会执行整数除法，结果向零截断，所以 7 / 2 得到 3。若想得到 3.5，需要至少一个操作数为浮点类型，例如 7.0 / 2。",
        },
        {
            "const-assignment",
            "const 常量",
            "C++ 通识",
            "基础语法",
            "简单",
            "下面这段代码执行时会发生什么？",
            "const int answer = 42;\nanswer = 0;",
            {"输出 0", "编译错误", "answer 被成功改为 0 并继续运行", "运行时抛出异常"},
            1,
            "const 声明的变量是只读的。answer 被初始化为 42 后不能再被赋值，编译器会报错（例如 assignment of read-only variable）。",
        },
        {
            "reference-basics",
            "引用的特性",
            "C++ 通识",
            "引用",
            "简单",
            "关于 C++ 引用（reference），下列说法正确的是？",
            "",
            {"引用可以不初始化，之后再绑定对象", "引用必须初始化，并且不能重新绑定到另一个对象", "引用本质上是一个可以为空的指针", "一个对象只能有一个引用"},
            1,
            "引用在声明时必须初始化，之后一直作为所绑定对象的别名，不能改为引用另一个对象。引用也不是空指针，一个对象可以有多个引用。",
        },
        {
            "sort-header",
            "sort 的头文件",
            "C++ 通识",
            "STL",
            "入门",
            "在 C++ 中调用 std::sort 对容器排序，通常需要额外包含哪个头文件？",
            "std::sort(v.begin(), v.end());",
            {"<algorithm>", "<vector>", "<string>", "<numeric>"},
            0,
            "std::sort 定义在 <algorithm> 中；对 vector 使用它时，同时还需要包含 <vector>。它通常以快速排序等混合算法实现，平均复杂度为 O(n log n)。",
        },
        {
            "missing-number",
            "缺失的数字",
            "算法基础",
            "数组 / 异或",
            "简单",
            "数组 nums = {0, 1, 2, 3, 5} 本应包含 0 到 5 的所有整数，但缺失了一个。下面程序用异或找出缺失值，输出是？",
            "#include <iostream>\nusing namespace std;\n\nint main() {\n    int nums[] = {0, 1, 2, 3, 5};\n    int missing = 5;  // 先与下标 0..5 异或\n    for (int i = 0; i < 5; ++i) {\n        missing ^= i ^ nums[i];\n    }\n    cout << missing << endl;\n    return 0;\n}",
            {"3", "4", "5", "6"},
            1,
            "把 0..5 全部异或，再异或数组里出现的 5 个数，成对的数字抵消为 0，剩下就是缺失的 4。异或满足 a^a=0 且 a^0=a，不需要额外空间。",
        },
        {
            "valid-anagram",
            "有效的字母异位词",
            "算法基础",
            "字符串 / 哈希表",
            "简单",
            "判断两个字符串 s 与 t 是否互为字母异位词（字母相同、顺序可不同）。关于下面实现，说法正确的是？",
            "#include <string>\n#include <algorithm>\nusing namespace std;\n\nbool isAnagram(string s, string t) {\n    if (s.size() != t.size()) return false;\n    sort(s.begin(), s.end());\n    sort(t.begin(), t.end());\n    return s == t;\n}",
            {"排序后比较需要 O(n log n) 时间", "该方法只能处理小写字母", "长度相同就一定是异位词", "排序会修改原字符串 s 和 t 的内容"},
            0,
            "先判长度、再各自排序后比较，时间复杂度主要来自 sort，为 O(n log n)。参数按值传递，函数内的排序不会影响调用方的原字符串；长度相同但字母不同也不能算异位词。",
        },
        {
            "vector-size-capacity",
            "size 与 capacity",
            "C++ 通识",
            "STL / vector",
            "简单",
            "关于 std::vector 的 size() 与 capacity()，下列说法正确的是？",
            "vector<int> v;\nv.reserve(10);\n// 此时 v.size() 与 v.capacity() 分别是？",
            {"size 为 10，capacity 为 10", "size 为 0，capacity 至少为 10", "size 为 0，capacity 一定为 0", "reserve 会改变已存在元素的个数"},
            1,
            "reserve(10) 只预留至少能容纳 10 个元素的空间，不改变元素个数，所以 size() 仍是 0，而 capacity() 至少为 10（具体实现可能更大）。",
        },
        {
            "range-for-loop",
            "范围 for 循环",
            "C++ 通识",
            "C++11",
            "入门",
            "关于 C++11 的范围 for 循环 `for (int x : v)`，下列说法正确的是？",
            "for (int x : v) {\n    x *= 2;\n}",
            {"循环体内修改 x 会改变 v 中对应元素", "x 是元素副本，修改 x 不会改变 v 中的元素", "范围 for 只能用于数组，不能用于 vector", "循环次数由 x 的类型决定"},
            1,
            "`for (int x : v)` 中的 x 是按值复制的局部变量，修改它不会影响 v。若要修改原元素，需写成引用 `for (int& x : v)`。范围 for 可用于任何提供 begin/end 的容器。",
        },
    };

    return questions;
}
