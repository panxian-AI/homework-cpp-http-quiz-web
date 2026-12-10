# 答题网站改造实战复盘（合订版）

- **项目仓库地址**：https://github.com/panxian-AI/homework-cpp-http-quiz-web
- **完成分支**：`feat-ai-question-bank`（最新版本；三个功能各在一条分支上，均已推送到远端）
- **作者姓名 / 学号**：潘子轩 / 20264047
- **版本区分**：
  - **v1.0（原先版本）**：只有答题卡 — `feat-answer-card`
  - **v2.0**：在 v1.0 基础上加整套倒计时 — `feat-countdown`
  - **v3.0（现在版本）**：在 v2.0 基础上加 AI 出题工作台与题库扩充 — `feat-ai-question-bank`
- **完成功能与分支**：
  1. 答题卡题号导航（第一梯队 ★☆☆☆☆）— `feat-answer-card`
  2. 整套倒计时（第二梯队 ★★★☆☆）— `feat-countdown`
  3. AI 出题工作台 + 扩充题库（第二梯队 ★★★☆☆）— `feat-ai-question-bank`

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

---

## v3.0｜功能三：AI 出题工作台 + 扩充题库（第二梯队 ★★★☆☆）

### 1. 我做了什么？
- **改动目标**：按第二梯队"扩充题库"任务，在 `src/questions.cpp` 里加 4 道自己的题（3 道力扣简单算法 + 1 道 C++ 通识），把内置题库从 15 扩到 19；同时按追加需求做一个 AI 出题工作台：填任意 OpenAI 兼容接口地址与 Key，可拉取模型列表，设置出题数量（1~10），出题模型生成题目后由审查模型二次校验，通过后入库，立即进入随机答题。
- **关键约束**：用户明确要求"尽量减少框架改变、尽量模块化、主要改在题库"。所以答题页 `quiz.html` / `quiz.js` 一行没动，判分接口 `/api/submit` 也没动；新增能力全部落在题库模块、3 个题库管理接口和一个独立管理页。
- **修改前后效果对比**（Gitee 图库直链在 GitHub 会被防盗链拦截，仓库内放同一张图的副本用于显示）：
  - 改前截图（首页 15 题、无 AI 入口）：![功能三改前首页](docs/screenshots/ai-before.png)（[图库原图](https://gitee.com/vibrant-landscape/photo/raw/master/ai-before-20261210203037.png)）
  - 改后截图（首页 19 题、有 AI 入口）：![功能三改后首页](docs/screenshots/ai-home.png)（[图库原图](https://gitee.com/vibrant-landscape/photo/raw/master/ai-home-20261210203037.png)）
  - 改后截图（AI 出题工作台）：![功能三管理页](docs/screenshots/ai-manage.png)（[图库原图](https://gitee.com/vibrant-landscape/photo/raw/master/ai-manage-20261210203037.png)）

### 2. AI 做了什么？我做了什么？
- **我给 AI 的关键提示词**：
  1. "按确认卡扩充题库：在 `questionBank()` 的 vector 末尾追加 4 道题，字段按 id/title/category/topic/difficulty/prompt/code/options/correctIndex/explanation 顺序写；`correctIndex` 按题库原始顺序，不要按打乱后的位置。"
  2. "尽量减少框架改变、尽量模块化、主要改变在题库那里。把 AI 生成题当成'生产题库的工具'：生成后审查、持久化到题库文件，答题时和内置题走同一套抽题和判分；答题页和判分接口不要改。"
  3. "出题数量可以自己设定：做成 1~10 的输入框，一次生成 N 道、一次审查 N 道、逐题入库，全程只走 2 次 AI 调用。"
- **AI 改了哪些文件**：
  - `src/questions.cpp`：新增 4 道固定题（`missing-number` / `valid-anagram` / `vector-size-capacity` / `range-for-loop`），内置题库 15→19；新增题库存储模块：最小 JSON 解析与序列化、`allQuestions()` 合并内置题与 AI 题、`addAiQuestion()` / `removeAiQuestion()` 带字段与 id 唯一性校验，数据落在 `data/ai-questions.json`。
  - `src/questions.hpp`：声明 `allQuestions()`、`addAiQuestion()`、`removeAiQuestion()`、`parseQuestionJson()`。
  - `src/quiz.cpp`：抽题与判分的数据源由 `questionBank()` 改成 `allQuestions()`（2 处），抽题洗牌与判分规则本身没动。
  - `server.cpp`：`/api/quiz` 的 `bankSize` 改成合并题库数量；新增 `GET /api/questions`、`POST /api/questions`、`DELETE /api/questions?id=` 三个题库管理接口。
  - `tests/quiz_tests.cpp`：题库数量断言 15→19；抽题来源断言改用合并题库；"超过题库"用例改成按题库实际大小 +1。
  - `public/manage.html` + `public/js/manage.js`（新增）：独立 AI 出题工作台，含接口配置、模型列表、数量设定、出题、二次审查、批量入库、已入库题管理。
  - `public/css/style.css`：新增管理页样式（独立 `.manage-` / `.field-` / `.preview-` / `.ai-` 前缀）与首页 AI 入口样式。
  - `public/index.html`：首页加"AI 出题 · 扩充题库"入口，题库数量 15→19。
  - `README.md`：功能列表、实现方式、接口文档、项目结构同步更新。
- **我踩的坑 / 驳回的建议**：
  - 判分链路必须先看清：`gradeAnswers()` 是按 id 从 `questionBank()` 查题的，AI 现场生成的题如果不在题库里，交卷会被判"提交的题目不存在"。所以定下"先入库再答题"的方案，而不是让 AI 题另走一套前端判分——后者会动到答题页和判分逻辑，违反"减少框架改变"。
  - 驳回"浏览器直接把答案也算出来"的写法，坚持正确答案只由后端在判分时返回，管理页预览里标出的正确项只是给老师核对用，不参与成绩计算。
  - `build.bat` 再次遇到服务占用 exe 的 `Permission denied`：先停后台服务再编译。
  - 联调时发现 `/api/quiz` 的 `bankSize` 仍写死内置题库数量，AI 题入库后统计不变；改成读合并题库，抽题本身早就用的是合并题库。
  - 管理页截图一度全白：DOM 和 CSS 都正常，原因是 `.ambient` 是 fixed、z-index 0，而 `.landing` / `.quiz-main` 都有 `position: relative; z-index: 1`，我新加的 `.manage-main` 漏了这两行，被固定背景层盖住。补上后正常显示。
  - Key 安全：明确要求 Key 只留在浏览器内存，输入框 `type=password` 且默认空，JS 不写 localStorage，正式代码不写死 Key；测试用的 Key 只在命令行环境变量里内联传入，用完即弃，全盘扫描确认无任何文件包含它。

### 3. 我怎么验证它是对的？
- **用到的命令**：
  - `build.bat`：编译服务端与测试程序，`All C++ quiz tests passed.`
  - `node --check public/js/manage.js`：语法检查通过
  - 本地接口脚本（未入库）：题库统计、入库、列表、连续抽题、判分、删除全链路
  - 临时 jsdom 脚本（未入库）：模拟点击，覆盖模型列表、数量越界拒绝、批量生成、二次审查、3 张预览卡片、逐题入库、Key 不落 localStorage，14 项全过
  - Edge 无头浏览器：真实页面加载后抓 DOM，确认管理页四个区块和数量输入框都渲染；截图存入图库
  - 真实 API 端到端（用户授权，仅测试）：一次生成 3 题 + 一次审查 + 逐题入库，`bankSize` 19→22，抽到新题且判对，随后清理回 19
  - 全盘密钥扫描：确认仓库与工作区无 Key
- **测试步骤**：
  1. `build.bat` 全过：内置题库 19 道、id 不重复、每题 4 个不重复选项、下标不越界。
  2. `GET /api/quiz` 返回 `bankSize=19`；`GET /api/questions` 返回 `builtIn=19, aiCount=0`。
  3. 入库一道测试题：统计变 20；连续 40 轮抽题能抽到新题，观测到 8 种选项顺序（打乱生效）。
  4. 用新题正确选项交卷：判为正确，`correctAnswer` 与 `explanation` 正常回显；删除后统计回到 19。
  5. 管理页把数量设为 0：拒绝并提示"1~10"，且不调用 AI 接口；设为 3：一次生成 3 题、一次审查、预览 3 张卡片、逐题入库 3 次。
  6. 真实调用验证：生成 3 道题（正确数量）、审查通过、批量入库使 `bankSize=22`，清理后 `aiCount=0`。
- **我能讲清的关键代码**：
  - `questions.cpp` 的 `allQuestions()`：先拷贝内置题库，再把 `data/ai-questions.json` 里的题按 id 去重追加。抽题 `drawQuestions()` 和判分 `gradeAnswers()` 都查它，所以 AI 题和内置题完全等价，答题页不需要知道题从哪来。
  - `addAiQuestion()` 的 `isValidQuestion()`：入库前校验必填字段、恰好 4 个互不重复选项、下标不越界，再对内置题和已入库题做 id 查重，拦住脏数据。
  - `MiniJson` 类：只实现本项目需要的 JSON 子集（对象、数组、字符串转义含 `\uXXXX`、数字），代码内聚在题库模块，不引入第三方库，符合"框架少改"。
  - `manage.js` 的 `generate()`：把"数量"写进出题提示词并校验返回数组长度等于设定值；审查一次返回整组修正结果，避免逐题两次调用导致成本与延迟翻倍。
  - `manage.js` 的 `approve()`：逐题 `POST /api/questions`，任一题失败即停下并报出题名，成功后清空预览并刷新统计与列表。

### 4. 收获
- **这次最难的一个点**：不是 AI 调用本身，而是"AI 生成的题怎么进入现有判分链路"。答案是从题库这一层解决——把 AI 题持久化进题库文件，让抽题和判分统一查合并题库，而不是在答题页另起一套判分。这样既满足"AI 写题入库"，又保住了答题框架零改动。
- **重做一次我会怎么改**：一开始就用"题库是唯一数据源"的视角画一遍数据流（内置题 → 合并题库 → 抽题 → 答题 → 判分），把 AI 出题定位成题库的上游生产者；另外新页面先核对页面级定位（`position/z-index`）再截图，避免这次"页面全白"的误判。

---

## 附录：三份【选题确认卡】（动工前填，归档留痕）

> 按教程要求，每个功能动工前先填确认卡，把「改什么、为什么、改哪些文件、怕什么、怎么算成功」定死，再交给 AI 动手。

### 卡一：答题卡题号导航（第一梯队 ★☆☆☆☆）

```text
- 我选的任务是：在答题页加答题卡（1~5 题号导航，点哪跳哪，答过的标绿）
- 为什么选它：改动小、肉眼可见，能顺便把前端状态与 DOM 渲染的流程走一遍
- 预计改动的文件：public/quiz.html、public/css/style.css、public/js/quiz.js
- 潜在风险：答案状态没同步导致"答了题号却不变绿"；点题号把交卷流程弄坏；"再来一组"残留上一轮的绿色
- 验收标准：点 1~5 都能跳对题；作答后对应题号立刻变绿；交卷、成绩页和"再来一组"照常
```

### 卡二：整套倒计时（第二梯队 ★★★☆☆）

```text
- 我选的任务是：答题页加 60 秒整套倒计时，归零自动交卷并提示
- 为什么选它：练"状态机 + 复用现有交卷函数"，全程只动前端，不用碰后端判分
- 预计改动的文件：public/quiz.html、public/css/style.css、public/js/quiz.js
- 潜在风险：有题没答时 submitQuiz() 会拒绝交卷；浏览器切后台节流让计时走慢；多个定时器叠加；手动交卷后表不停
- 验收标准：倒数正常且最后 10 秒有警示；归零自动交卷且只交一次并显示提示；手动交卷后停表；"再来一组"重置回 60
```

### 卡三：AI 出题工作台 + 扩充题库（第二梯队 ★★★☆☆）

```text
- 我选的任务是：内置题库 15→19（加 4 道自己的题），并做 AI 出题工作台（生成→审查→入库→参与抽题判分）
- 为什么选它：第二梯队"扩充题库"；同时验证"AI 只当题库生产工具、答题框架不动"这条边界
- 预计改动的文件：src/questions.hpp、src/questions.cpp、src/quiz.cpp（换数据源）、server.cpp（题库管理接口）、
  tests/quiz_tests.cpp、public/manage.html、public/js/manage.js、public/index.html、public/css/style.css、README.md、REPORT.md
- 潜在风险：AI 题不先入库，判分时会报"提交的题目不存在"；/api/quiz 的 bankSize 写死；Key 泄露；
  新页面漏了页面级定位被固定背景层盖成全白
- 验收标准：build.bat 全过且内置 19 题；入库后 bankSize 增加、能抽到且判对、删除后回 19；
  Key 不落盘不进仓库；管理页四个区块与数量输入框正常可见可用
```
