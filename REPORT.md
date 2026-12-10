# 答题网站改造实战复盘（合订版）

- **项目仓库地址**：https://github.com/panxian-AI/homework-cpp-http-quiz-web
- **作者姓名 / 学号**：潘子轩 / 20264047
- **版本区分**：
  - **v1.0（原先版本）**：只有答题卡 — `feat-answer-card`
  - **v2.0（现在版本）**：在 v1.0 基础上加整套倒计时 — `feat-countdown`
- **完成功能与分支**：
  1. 答题卡题号导航（第一梯队 ★☆☆☆☆）— `feat-answer-card`
  2. 整套倒计时（第二梯队 ★★★☆☆）— `feat-countdown`

---

## v1.0｜功能一：答题卡题号导航（第一梯队 ★☆☆☆☆）

### 1. 我做了什么？
- **改动目标**：在答题页加答题卡（1~5 题号导航，点题号跳转，答过的题号标绿）。属于第一梯队任务，只动 `public/` 下的三个文件，不改后端与判分规则。
- **修改前后效果对比**（Gitee 图库直链被 GitHub 防盗链拦截，故在仓库内放同一张图的副本用于显示）：
  - 改前截图：![功能一改前答题页](docs/screenshots/before.png)（[图库原图](https://gitee.com/vibrant-landscape/photo/raw/master/answer-card-before-20261210193236.png)）
  - 改后截图：![功能一改后答题页（答题卡）](docs/screenshots/after.png)（[图库原图](https://gitee.com/vibrant-landscape/photo/raw/master/answer-card-after-20261210193236.png)）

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

---

## v2.0｜功能二：整套倒计时（第二梯队 ★★★☆☆）

### 1. 我做了什么？
- **改动目标**：答题页加 60 秒倒计时，归零后自动调用现有的 `submitQuiz()` 交卷并提示“时间到，已自动交卷”。只动 `public/` 下三个前端文件，不改后端与判分规则。
- **修改前后效果对比**（同样在仓库内放图库副本用于显示）：
  - 改前截图（有答题卡、无倒计时）：![功能二改前答题页](docs/screenshots/countdown-before.png)（[图库原图](https://gitee.com/vibrant-landscape/photo/raw/master/countdown-before-20261210195506.png)）
  - 改后截图（进度条行显示倒计时）：![功能二改后答题页（倒计时）](docs/screenshots/countdown-after.png)（[图库原图](https://gitee.com/vibrant-landscape/photo/raw/master/countdown-after-20261210195506.png)）

### 2. AI 做了什么？我做了什么？
- **我给 AI 的关键提示词**：
  1. “按确认卡完成整套倒计时：归零前必须处理‘有题没答’——现有 submitQuiz() 遇到空答案会弹回未答题并拒绝交卷，要么先补齐，要么走强制交卷分支，不能让倒计时到 0 还交不出去。”
  2. “手动交卷后计时必须停掉，成绩页不能再掉秒；‘再来一组’要重置回 60 秒；别叠出多个定时器。”
- **AI 改了哪些文件**：
  - `public/quiz.html`：在进度条那一行（`answeredText` 之后）加了一个 `.quiz-timer` 胶囊，显示“剩余 / 秒”；成绩页加了一条默认隐藏的 `#resultNotice` 提示“时间到，已自动交卷”。
  - `public/css/style.css`：新增 `.quiz-timer` 胶囊样式，最后 10 秒切 `.is-urgent`（红色 + 呼吸动画），620px 断点做了小屏适配；`prefers-reduced-motion` 下动画自动关闭；新增 `.result-notice` 提示条样式。
  - `public/js/quiz.js`：新增 `startCountdown()` / `stopCountdown()` / `renderCountdown()` / `submitOnTimeout()`；用 `countdownDeadline + Date.now()` 计算剩余秒而不是简单自减，避免后台节流导致计时不准；归零时先给未答的题补一个合法选项，再复用现有 `submitQuiz()`；成功后 `stopCountdown()`，`resetForNewRound()` 里重置到 60 秒并隐藏提示。
- **我踩的坑 / 驳回的建议**：
  - 最关键的一处约束：后端 `quiz.cpp` 校验每个 `selected` 必须非空且属于该题选项，所以超时不能传空字符串。让 AI 在 `submitOnTimeout()` 里把未答的题补成该题第一个选项，既满足校验，又保证已答答案不被覆盖。
  - 驳回“定时器回调里直接自减计数”的写法：浏览器切后台会节流 `setInterval`，自减会走慢。改用截止时间算 `Math.ceil((deadline - now)/1000)`，回到前台立刻对上真实时间。
  - 交卷进行中（`state.submitting`）定时器不再推进也不触发归零，避免重复交卷；交卷失败后继续正常计时，用户可以重试。

### 3. 我怎么验证它是对的？
- **用到的命令**：
  - `node --check public/js/quiz.js`：语法检查通过
  - 临时 jsdom 脚本（未入库）：把 `Date.now` 和 `setInterval` 换成可控假时钟，把 60 秒压缩到瞬间，跑完 21 项验收全部通过
  - Edge 无头浏览器：真实页面加载后抓 DOM，确认 `#timerValue` 从 60 正常倒数到 51，截图存入图库
  - `build.bat`：编译服务端与测试程序，`All C++ quiz tests passed.`（本次为纯前端改动，后端测试仍全过）
  - `git diff --stat`：确认只动 3 个前端文件
- **测试步骤**：
  1. 进入答题页显示 60 并开始倒数；推进 50 秒后显示 10，进入红色警示样式。
  2. 只答第 1 题（选 D），推进到剩余 9 秒，确认每秒只减 1。
  3. 归零后自动交卷：确认 `/api/submit` 只调用一次，进入成绩页，`submitCalls=1`。
  4. 检查提交体：5 个 `selected` 齐全；第 1 题仍是 D 没被覆盖；未答的 2~5 题补成各题第一个选项 A；成绩为 1（只有第 1 题对）。
  5. 成绩页显示“时间到，已自动交卷”提示，5 张 review-card 正常；定时器已清除。
  6. 点“再来一组”：计时重置为 60、超时提示消失、定时器重新启动。
- **我能讲清的关键代码**：
  - `startCountdown()` 每 200ms 用 `Math.ceil((countdownDeadline - Date.now()) / 1000)` 算剩余秒，只有变化才更新 DOM：定时器轮询频率与显示精度解耦，既省渲染又不会因后台节流走慢。
  - `submitOnTimeout()` 里 `if (typeof state.answers[index] !== 'string') state.answers[index] = question.options[0]`：只补空答案，已有选择一律不动；补的是合法选项，能过后端校验。
  - 定时器回调开头 `if (state.submitted) stopCountdown()` 和 `if (state.submitting) return`：成绩页不会再掉秒，提交过程中也不会二次触发归零。
  - `resetForNewRound()` 里 `stopCountdown()` + `renderCountdown(60)`：先清掉上一轮的 interval 再重置显示，避免多个定时器叠加。

### 4. 收获
- **这次最难的一个点**：不是“怎么倒数”，而是“归零时怎么安全交卷”。现有 `submitQuiz()` 会拒绝带空答案的提交，直接调用等于没交；最后用“补齐空答案 + 复用现有交卷函数”解决，既没碰后端，也没破坏判分。
- **重做一次我会怎么改**：一开始就按截止时间而不是自减计数来设计计时器，省掉后台节流的坑；把“交卷中/已交卷/重开”三种状态的停表时机写成明确检查项，再交给 AI 实现。
