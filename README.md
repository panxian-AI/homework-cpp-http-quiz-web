# 算法入门 · C++ 随机答题

一个蓝白配色的轻量答题网站：从 15 道「力扣简单入门算法 + C++ 通识」单选题中随机抽取 5 道，答完后由 C++ 后端判分，并可以逐题回顾答案与解析。

前端只用原生 HTML / CSS / JavaScript，负责点击选项、上一题 / 下一题、交卷和页面切换；后端是独立的 C++17 HTTP 服务，不依赖 Node.js、第三方框架或数据库。

## 功能

- 首页包含「算法入门」大标题和「开始答题」跳转按钮。
- 每轮从 15 道题中随机抽取 5 道不重复的题目，选项顺序也会随机打乱。
- 点击选项作答，可前后翻题修改答案。
- 答题页提供 1~5 答题卡：点击题号直接跳题，当前题高亮，已作答题号标绿；交卷后按钮禁用，“再来一组”时自动重置。
- 答题页有 60 秒倒计时（v2.0），最后 10 秒红色警示；归零自动交卷，未答的题按空白计入；手动交卷后停表，“再来一组”时重置。
- 答完 5 题后交卷，后端判分并展示得分、答对 / 答错数和正确率。
- 自动展示 5 道题的完整回顾：正确答案、自己的选择、逐题解析。
- 支持「再来一组」和返回首页。
- 桌面 / 手机响应式，保留蓝白视觉与基础交互动效。

## 实现方式

### 随机抽题：随机优先级堆

`src/quiz.cpp` 给题库中的每道题生成一个随机优先级，放入 `std::priority_queue`（最大堆），然后弹出优先级最高的 5 道题。它等价于随机抽取一个 5 题子集，也把「堆」用在了一个真实而简单的位置。

抽中题目后，再用 `std::shuffle` 打乱每道题的选项顺序。浏览器拿不到正确答案和答案下标。

### 判分：服务端校验

服务端接收 5 个 `id + selected`，用 `std::unordered_map` 查找题目，检查：

- 是否恰好 5 道题；
- 题目 id 是否重复；
- 题目是否存在；
- 选项是否属于该题。

正确性判断只在 C++ 中进行，响应里的 `correct`、`correctAnswer` 和 `explanation` 才在交卷后返回。

### HTTP 与数据格式

服务端用原生 socket 实现了一个最小的 HTTP/1.1 服务：

- 提供 `public/` 下的静态页面资源；
- `GET /api/quiz` 返回 JSON 题目；
- `POST /api/submit` 使用 `application/x-www-form-urlencoded` 提交答案，避免为了简单项目引入 JSON 解析依赖；
- 服务只监听 `127.0.0.1`，默认端口 `3000`。

## 运行

首次使用请先执行 `build.bat` 编译；仓库不提交 `.exe` 构建产物。已经生成 `algo_quiz_server.exe` 后，直接运行：

```bat
run.bat
```

或者：

```bat
algo_quiz_server.exe 3000
```

然后在浏览器打开 <http://127.0.0.1:3000>。

服务需要在项目根目录启动，才能找到 `public/` 静态文件；`run.bat` 会自动切到脚本所在目录。

换端口：

```bat
algo_quiz_server.exe 3001
```

也支持 `PORT` 环境变量：

```bat
set PORT=3001
algo_quiz_server.exe
```

## 编译与测试

需要 Windows 下的 MinGW g++，并支持 C++17。当前项目使用 g++ 16.2 编译验证。

一键编译服务端、编译并运行 C++ 测试：

```bat
build.bat
```

手动编译命令：

```bat
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -finput-charset=UTF-8 -fexec-charset=UTF-8 -static server.cpp src\quiz.cpp src\questions.cpp -o algo_quiz_server.exe -lws2_32
```

测试：

```bat
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -finput-charset=UTF-8 -fexec-charset=UTF-8 -static tests\quiz_tests.cpp src\quiz.cpp src\questions.cpp -o tests\quiz_tests.exe
tests\quiz_tests.exe
```

测试覆盖题库结构、随机抽取、选项集合、满分 / 零分和非法提交。

## 接口

### `GET /api/quiz`

```json
{
  "count": 5,
  "bankSize": 15,
  "questions": [
    {
      "id": "two-sum",
      "title": "两数之和",
      "category": "算法基础",
      "topic": "哈希表",
      "difficulty": "入门",
      "prompt": "给定整数数组……",
      "code": "nums = [2, 7, 11, 15]\ntarget = 9",
      "options": ["[0, 1]", "[2, 3]", "[1, 2]", "[0, 3]"]
    }
  ]
}
```

### `POST /api/submit`

请求体为表单编码，重复 5 组 `id` 和 `selected`：

```text
id=two-sum&selected=%5B0%2C+1%5D&id=...&selected=...
```

返回：

```json
{
  "score": 4,
  "total": 5,
  "results": [
    {
      "id": "two-sum",
      "selected": "[0, 1]",
      "correct": true,
      "correctAnswer": "[0, 1]",
      "explanation": "2 + 7 = 9，对应下标 0 和 1……"
    }
  ]
}
```

## 项目结构

```text
.
├── server.cpp              # C++ HTTP 服务、静态文件、API
├── src/
│   ├── questions.hpp
│   ├── questions.cpp       # 15 道题库
│   ├── quiz.hpp
│   └── quiz.cpp            # 堆抽题与服务端判分
├── tests/
│   └── quiz_tests.cpp
├── public/
│   ├── index.html          # 首页
│   ├── quiz.html           # 答题 / 成绩 / 回顾
│   ├── css/style.css
│   ├── js/quiz.js
│   └── favicon.svg
├── build.bat
├── run.bat
└── README.md
```
