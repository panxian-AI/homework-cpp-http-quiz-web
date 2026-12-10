# 答题网站改造实战复盘

- **项目仓库地址**：https://github.com/panxian-AI/homework-cpp-http-quiz-web
- **完成分支**：feat-answer-card
- **作者姓名 / 学号**：潘子轩 / 20264047

### 1. 我做了什么？
- **改动目标**：在答题页加答题卡（1~5 题号导航，点题号跳转，答过的题号标绿）。属于第一梯队任务，只动 `public/` 下的三个文件，不改后端与判分规则。
- **修改前后效果对比**（Gitee 图库直链被 GitHub 防盗链拦截，故在仓库内放同一张图的副本用于显示）：
  - 改前截图：![改前答题页](docs/screenshots/before.png)（[图库原图](https://gitee.com/vibrant-landscape/photo/raw/master/answer-card-before-20261210193236.png)）
  - 改后截图：![改后答题页（答题卡）](docs/screenshots/after.png)（[图库原图](https://gitee.com/vibrant-landscape/photo/raw/master/answer-card-after-20261210193236.png)）

### 2. AI 做了什么？我做了什么？
- **我给 AI 的关键提示词**：
  1. “先写【我的选题确认卡】，只确认任务、文件、风险和验收标准，不要改代码。”——先把边界定死，避免 AI 一上来就大改。
  2. “用这个确认卡完成：只改 `public/quiz.html`、`public/css/style.css`、`public/js/quiz.js`；点题号要复用现成的 `goToQuestion()`，不要重写切题逻辑；不要碰上一题/下一题和交卷流程。”
- **AI 改了哪些文件**：
  - `public/quiz.html`：只在进度条与题目卡片之间新增一行 `<nav class="answer-card" id="answerCard" aria-label="答题卡"></nav>`，作为题号按钮的容器。
  - `public/css/style.css`：新增 `.answer-card` 容器样式、`.answer-card-button` 按钮样式及 `.is-current` / `.is-answered` 两种状态；在 620px 断点补了小屏尺寸，没有重排原页面。
  - `public/js/quiz.js`：新增 `buildAnswerCard()` 生成 5 个按钮并把点击接到 `goToQuestion(index)`；新增 `updateAnswerCard()` 同步高亮、绿色已答状态和禁用态；在 `updateNavigation()` 开头调用它，使“选答案 / 切题 / 交卷 / 重开”都能同步；在 `resetForNewRound()` 里清空容器，防止“再来一组”残留绿色。
- **我踩的坑 / 驳回的建议**：
  - 服务还在后台运行时直接跑 `build.bat`，链接器报 `cannot open output file algo_quiz_server.exe: Permission denied`。原因是 `run.bat` 启动的进程占着 exe；先停掉后台服务再编译就通过了。不是代码问题。
  - 明确要求复用已有的 `goToQuestion()`，驳回“再写一个 switchQuestion()”的做法，避免两套切题逻辑互相打架。
  - 特意检查了交卷后的状态：按钮在 `state.submitting || state.submitted` 时禁用；点“再来一组”走 `resetForNewRound()` 清空并重建答题卡，没有沿用上一轮的绿色。

### 3. 我怎么验证它是对的？
- **用到的命令**：
  - `build.bat`：编译服务端与测试程序，`All C++ quiz tests passed.`
  - `run.bat 3333`：启动服务（本机 3000/3001 被其它程序占用，项目支持端口参数，没有去动占用端口的进程）
  - `git diff` / `git status --short`：确认只有 3 个前端文件新增了 120 行，没有删除原逻辑，也没有混进 `.exe`
  - `node --check public/js/quiz.js`：语法检查通过
  - 临时 jsdom 脚本（未入库）：模拟真实点击，跑完 7 项验收全部通过
- **测试步骤**：
  1. 原版先跑通：完整答一轮、交卷、看到成绩与错题解析，确认基线正常。
  2. 点答题卡 1~5，当前题号跟着高亮，题目内容跳到对应题。
  3. 在第 3 题选答案，第 3 个题号立刻变绿；跳到第 1 题再跳回来，答案还在、绿色还在，第 1 题号没变绿。
  4. 首题点“上一题”仍是禁用；点“下一题”正常前进，乱点题号不越界。
  5. 五题全部作答后交卷，成绩 5/5、5 张错题回顾卡片正常显示，题号按钮禁用。
  6. 点“再来一组”，回到答题页，5 个题号重新生成、全部未作答、第 1 题高亮。
- **我能讲清的关键代码**：
  - `public/js/quiz.js` 的 `button.addEventListener('click', () => goToQuestion(index))`：题号按钮没有自己维护“当前第几题”，而是调用原来给上一题/下一题用的函数，所以交卷、判分那套流程完全不受影响。
  - `updateAnswerCard()` 里的 `button.classList.toggle('is-answered', typeof state.answers[index] === 'string')`：是否变绿只看 `state.answers` 里对应位置有没有字符串答案，不从 DOM 猜，因此选完答案立刻刷新就不会漏。
  - `updateNavigation()` 第一行 `updateAnswerCard()`：原来选答案和切题都会调 `updateNavigation`，把同步塞在这里，一处改动覆盖所有入口。
  - `resetForNewRound()` 里的 `els.answerCard.replaceChildren()`：新一组直接清空重建，从根上避免上一轮的绿色残留。

### 4. 收获
- **这次最难的一个点**：想清楚“答题卡状态应该跟着谁走”。最后确定唯一数据源是 `state.answers` + `state.currentIndex`，DOM 只是投影；只要选答案和切题时都刷新投影，就不会出现“答了题号却不变绿”。
- **重做一次我会怎么改**：一开始就把验收表写成可执行的检查项（像这次的 7 项），而不是只靠肉眼点几下；另外先停服务再编译，避免 `Permission denied` 这种与代码无关的干扰。
