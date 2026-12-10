'use strict';

(() => {
  const QUIZ_SIZE = 5;
  const QUIZ_TIME_LIMIT_SECONDS = 60;
  const RING_CIRCUMFERENCE = 2 * Math.PI * 52;
  const LETTERS = ['A', 'B', 'C', 'D', 'E', 'F'];

  class RequestError extends Error {}

  let countdownTimerId = null;
  let countdownDeadline = 0;
  let lastRenderedSeconds = QUIZ_TIME_LIMIT_SECONDS;

  const state = {
    questions: [],
    answers: [],
    currentIndex: 0,
    results: [],
    score: 0,
    submitted: false,
    submitting: false,
    timedOut: false,
  };

  const els = {
    loadingView: document.getElementById('loadingView'),
    errorView: document.getElementById('errorView'),
    errorMessage: document.getElementById('errorMessage'),
    reloadQuiz: document.getElementById('reloadQuiz'),
    quizView: document.getElementById('quizView'),
    quizCounter: document.getElementById('currentQuestionNumber'),
    quizProgress: document.getElementById('quizProgress'),
    progressFill: document.getElementById('progressFill'),
    answeredText: document.getElementById('answeredText'),
    quizTimer: document.getElementById('quizTimer'),
    timerValue: document.getElementById('timerValue'),
    answerCard: document.getElementById('answerCard'),
    questionCard: document.getElementById('questionCard'),
    questionTags: document.getElementById('questionTags'),
    questionTitle: document.getElementById('questionTitle'),
    questionPrompt: document.getElementById('questionPrompt'),
    questionCodeBlock: document.getElementById('questionCodeBlock'),
    questionCode: document.getElementById('questionCode'),
    optionsList: document.getElementById('optionsList'),
    prevButton: document.getElementById('prevButton'),
    nextButton: document.getElementById('nextButton'),
    nextButtonLabel: document.getElementById('nextButtonLabel'),
    nextButtonArrow: document.getElementById('nextButtonArrow'),
    actionHint: document.getElementById('actionHint'),
    resultView: document.getElementById('resultView'),
    resultTitle: document.getElementById('resultTitle'),
    resultMessage: document.getElementById('resultMessage'),
    resultNotice: document.getElementById('resultNotice'),
    scoreRing: document.getElementById('scoreRing'),
    scoreValue: document.getElementById('scoreValue'),
    scoreProgress: document.getElementById('scoreProgress'),
    correctStat: document.getElementById('correctStat'),
    wrongStat: document.getElementById('wrongStat'),
    accuracyStat: document.getElementById('accuracyStat'),
    reviewList: document.getElementById('reviewList'),
    restartButton: document.getElementById('restartButton'),
  };

  const prefersReducedMotion = window.matchMedia('(prefers-reduced-motion: reduce)');

  function padNumber(value) {
    return String(value).padStart(2, '0');
  }

  function showView(name) {
    const views = {
      loading: els.loadingView,
      error: els.errorView,
      quiz: els.quizView,
      result: els.resultView,
    };

    Object.values(views).forEach((view) => {
      view.hidden = view !== views[name];
    });
  }

  function scrollToTop() {
    window.scrollTo({
      top: 0,
      behavior: prefersReducedMotion.matches ? 'auto' : 'smooth',
    });
  }

  async function readApiError(response, fallback) {
    try {
      const payload = await response.json();
      if (payload && typeof payload.error === 'string' && payload.error.trim()) {
        return payload.error;
      }
    } catch {
      // 非 JSON 响应时使用兜底文案。
    }
    return `${fallback}（HTTP ${response.status}）`;
  }

  function isValidQuiz(payload) {
    if (!payload || !Array.isArray(payload.questions) || payload.questions.length !== QUIZ_SIZE) {
      return false;
    }

    const ids = new Set();
    return payload.questions.every((question) => {
      if (!question || typeof question !== 'object') return false;
      if (typeof question.id !== 'string' || ids.has(question.id)) return false;
      if (typeof question.title !== 'string' || typeof question.prompt !== 'string') return false;
      if (typeof question.category !== 'string' || typeof question.topic !== 'string') return false;
      if (typeof question.difficulty !== 'string' || typeof question.code !== 'string') return false;
      if (!Array.isArray(question.options) || question.options.length < 2) return false;
      if (!question.options.every((option) => typeof option === 'string' && option)) return false;

      ids.add(question.id);
      return true;
    });
  }

  function resetScoreRing() {
    els.scoreProgress.style.transition = 'none';
    els.scoreProgress.style.strokeDasharray = String(RING_CIRCUMFERENCE);
    els.scoreProgress.style.strokeDashoffset = String(RING_CIRCUMFERENCE);
    void els.scoreProgress.getBoundingClientRect();
    els.scoreProgress.style.transition = '';
  }

  function resetForNewRound() {
    stopCountdown();
    state.questions = [];
    state.answers = [];
    state.currentIndex = 0;
    state.results = [];
    state.score = 0;
    state.submitted = false;
    state.submitting = false;
    state.timedOut = false;
    renderCountdown(QUIZ_TIME_LIMIT_SECONDS);
    els.resultNotice.hidden = true;

    els.optionsList.replaceChildren();
    els.answerCard.replaceChildren();
    els.reviewList.replaceChildren();
    els.questionTags.replaceChildren();
    resetScoreRing();
  }

  async function loadQuiz() {
    resetForNewRound();
    showView('loading');
    scrollToTop();

    try {
      const response = await fetch('/api/quiz', {
        method: 'GET',
        headers: { Accept: 'application/json' },
        cache: 'no-store',
      });

      if (!response.ok) {
        throw new RequestError(await readApiError(response, '题目加载失败'));
      }

      const payload = await response.json();
      if (!isValidQuiz(payload)) {
        throw new RequestError('题目数据不完整，请重新加载一次。');
      }

      state.questions = payload.questions;
      state.answers = new Array(QUIZ_SIZE).fill(null);
      buildAnswerCard();

      showView('quiz');
      renderQuestion({ focus: false });
      startCountdown();
    } catch (error) {
      els.errorMessage.textContent = error instanceof RequestError
        ? error.message
        : '没有连上 C++ 答题服务，请确认 algo_quiz_server.exe 正在运行。';
      showView('error');
    }
  }

  function createTag(text, extraClass = '') {
    const tag = document.createElement('span');
    tag.className = `tag${extraClass ? ` ${extraClass}` : ''}`;
    tag.textContent = text;
    return tag;
  }

  function renderQuestion({ focus = false } = {}) {
    const question = state.questions[state.currentIndex];
    if (!question) return;

    els.quizCounter.textContent = padNumber(state.currentIndex + 1);
    els.questionTitle.textContent = question.title;
    els.questionPrompt.textContent = question.prompt;

    if (question.code) {
      els.questionCode.textContent = question.code;
      els.questionCodeBlock.hidden = false;
    } else {
      els.questionCode.textContent = '';
      els.questionCodeBlock.hidden = true;
    }

    els.questionTags.replaceChildren(
      createTag(question.category, 'tag--accent'),
      createTag(question.topic),
      createTag(question.difficulty, 'tag--difficulty'),
    );

    renderOptions(question);
    updateProgress();
    updateNavigation();

    els.questionCard.classList.remove('is-entering');
    void els.questionCard.offsetWidth;
    els.questionCard.classList.add('is-entering');

    if (focus) {
      els.questionTitle.focus({ preventScroll: true });
      const cardTop = els.questionCard.getBoundingClientRect().top;
      if (cardTop < 12) {
        els.questionCard.scrollIntoView({
          behavior: prefersReducedMotion.matches ? 'auto' : 'smooth',
          block: 'start',
        });
      }
    }
  }

  function renderOptions(question) {
    const fragment = document.createDocumentFragment();
    const selected = state.answers[state.currentIndex];

    question.options.forEach((optionText, index) => {
      const option = document.createElement('label');
      option.className = 'option';
      option.dataset.index = String(index);

      const input = document.createElement('input');
      input.type = 'radio';
      input.className = 'option-input';
      input.name = `question-${question.id}`;
      input.value = optionText;
      input.checked = selected === optionText;

      const letter = document.createElement('span');
      letter.className = 'option-letter';
      letter.textContent = LETTERS[index] || String(index + 1);

      const text = document.createElement('span');
      text.className = 'option-text';
      text.textContent = optionText;

      const indicator = document.createElement('span');
      indicator.className = 'option-indicator';
      indicator.setAttribute('aria-hidden', 'true');

      if (input.checked) {
        option.classList.add('is-selected');
      }

      option.append(input, letter, text, indicator);
      fragment.append(option);
    });

    els.optionsList.replaceChildren(fragment);
  }

  function answeredCount() {
    return state.answers.filter((answer) => typeof answer === 'string').length;
  }

  function updateProgress() {
    const count = answeredCount();
    els.progressFill.style.width = `${(count / QUIZ_SIZE) * 100}%`;
    els.answeredText.textContent = `已作答 ${count} / ${QUIZ_SIZE}`;
    els.quizProgress.setAttribute('aria-valuenow', String(count));
  }

  function buildAnswerCard() {
    const fragment = document.createDocumentFragment();

    state.questions.forEach((_, index) => {
      const button = document.createElement('button');
      button.type = 'button';
      button.className = 'answer-card-button';
      button.dataset.index = String(index);
      button.textContent = String(index + 1);
      button.addEventListener('click', () => goToQuestion(index));
      fragment.append(button);
    });

    els.answerCard.replaceChildren(fragment);
  }

  function updateAnswerCard() {
    els.answerCard.querySelectorAll('.answer-card-button').forEach((button, index) => {
      const answered = typeof state.answers[index] === 'string';
      const current = index === state.currentIndex;

      button.classList.toggle('is-answered', answered);
      button.classList.toggle('is-current', current);
      button.disabled = state.submitting || state.submitted;

      if (current) {
        button.setAttribute('aria-current', 'step');
      } else {
        button.removeAttribute('aria-current');
      }
      button.setAttribute('aria-label', `第 ${index + 1} 题，${answered ? '已作答' : '未作答'}`);
    });
  }

  function setHint(text, isError = false) {
    els.actionHint.textContent = text;
    els.actionHint.classList.toggle('is-error', isError);
  }

  function renderCountdown(seconds) {
    const value = Math.max(0, seconds);
    els.timerValue.textContent = String(value);
    els.quizTimer.classList.toggle('is-urgent', value > 0 && value <= 10);
    els.quizTimer.setAttribute('aria-label', `剩余时间 ${value} 秒`);
  }

  function stopCountdown() {
    if (countdownTimerId !== null) {
      window.clearInterval(countdownTimerId);
      countdownTimerId = null;
    }
  }

  function startCountdown(seconds = QUIZ_TIME_LIMIT_SECONDS) {
    stopCountdown();
    countdownDeadline = Date.now() + seconds * 1000;
    lastRenderedSeconds = seconds;
    renderCountdown(seconds);

    countdownTimerId = window.setInterval(() => {
      if (state.submitted) {
        stopCountdown();
        return;
      }
      if (state.submitting) return;

      const remaining = Math.max(0, Math.ceil((countdownDeadline - Date.now()) / 1000));
      if (remaining !== lastRenderedSeconds) {
        lastRenderedSeconds = remaining;
        renderCountdown(remaining);
      }

      if (remaining === 0) {
        stopCountdown();
        submitOnTimeout();
      }
    }, 200);
  }

  function submitOnTimeout() {
    if (state.submitting || state.submitted || state.questions.length !== QUIZ_SIZE) return;

    state.questions.forEach((question, index) => {
      if (typeof state.answers[index] !== 'string') {
        state.answers[index] = question.options[0];
      }
    });
    state.timedOut = true;
    updateProgress();
    updateNavigation();
    submitQuiz();
  }

  function updateNavigation() {
    updateAnswerCard();

    const isLast = state.currentIndex === state.questions.length - 1;
    const remaining = QUIZ_SIZE - answeredCount();

    els.prevButton.disabled = state.submitting || state.currentIndex === 0;
    els.nextButton.classList.toggle('is-loading', state.submitting);

    if (state.submitting) {
      els.nextButton.disabled = true;
      els.nextButtonLabel.textContent = '判分中…';
      els.nextButtonArrow.textContent = '…';
      setHint('正在核对答案');
      return;
    }

    els.nextButtonArrow.textContent = isLast ? '✓' : '→';
    els.nextButtonLabel.textContent = isLast ? '提交答卷' : '下一题';
    els.nextButton.disabled = isLast && remaining > 0;
    setHint(
      isLast
        ? (remaining > 0 ? `还有 ${remaining} 题未作答` : '全部完成，可以交卷')
        : '答案可以随时修改',
    );
  }

  function goToQuestion(index, focus = true) {
    if (state.submitting || state.submitted) return;
    if (!Number.isInteger(index) || !state.questions[index]) return;
    if (index === state.currentIndex) return;

    state.currentIndex = index;
    renderQuestion({ focus });
  }

  function setOptionsDisabled(disabled) {
    els.optionsList.querySelectorAll('.option-input').forEach((input) => {
      input.disabled = disabled;
    });
    els.optionsList.querySelectorAll('.option').forEach((option) => {
      option.classList.toggle('is-disabled', disabled);
    });
  }

  async function submitQuiz() {
    if (state.submitting || state.submitted || state.questions.length !== QUIZ_SIZE) return;

    const unanswered = state.answers.findIndex((answer) => typeof answer !== 'string');
    if (unanswered !== -1) {
      goToQuestion(unanswered);
      setHint(`请先完成第 ${unanswered + 1} 题`, true);
      return;
    }

    state.submitting = true;
    updateNavigation();
    setOptionsDisabled(true);

    try {
      const body = new URLSearchParams();
      state.questions.forEach((question, index) => {
        body.append('id', question.id);
        body.append('selected', state.answers[index]);
      });

      const response = await fetch('/api/submit', {
        method: 'POST',
        headers: {
          Accept: 'application/json',
          'Content-Type': 'application/x-www-form-urlencoded;charset=UTF-8',
        },
        body: body.toString(),
      });

      if (!response.ok) {
        throw new RequestError(await readApiError(response, '交卷失败'));
      }

      const payload = await response.json();
      if (
        !payload ||
        !Number.isInteger(payload.score) ||
        !Array.isArray(payload.results) ||
        payload.results.length !== QUIZ_SIZE
      ) {
        throw new RequestError('判分结果不完整，请再交一次卷。');
      }

      const resultById = new Map(payload.results.map((result) => [result.id, result]));
      const results = state.questions.map((question) => {
        const result = resultById.get(question.id);
        if (!result || typeof result.correctAnswer !== 'string' || typeof result.explanation !== 'string') {
          throw new RequestError('判分结果不完整，请再交一次卷。');
        }
        return result;
      });

      const calculatedScore = results.filter((result) => result.correct).length;
      if (calculatedScore !== payload.score) {
        throw new RequestError('判分结果不一致，请再试一次。');
      }

      state.results = results;
      state.score = calculatedScore;
      state.submitted = true;
      state.submitting = false;
      stopCountdown();

      showView('result');
      renderResult();
      scrollToTop();
      window.requestAnimationFrame(() => {
        els.resultTitle.focus({ preventScroll: true });
      });
    } catch (error) {
      state.submitting = false;
      setOptionsDisabled(false);
      updateNavigation();
      setHint(
        error instanceof RequestError ? error.message : '交卷失败，请确认 C++ 答题服务正在运行。',
        true,
      );
    }
  }

  function getResultCopy(score) {
    if (score === 5) {
      return {
        title: '五题全对，思路发着光。',
        message: '不是运气，是每一个判断都站住了。把这份手感收好，下一轮换个题组再见。',
      };
    }
    if (score === 4) {
      return {
        title: '已经很稳，只差一点点。',
        message: '四题答对，离满分只差一小步。看看那道错题，下一次就是你的。',
      };
    }
    if (score === 3) {
      return {
        title: '基础成形，再走一遍。',
        message: '三题答对，入门的路已经有轮廓了。把没拿稳的两道题慢慢拆开看。',
      };
    }
    if (score === 2) {
      return {
        title: '慢一点，把错题拆开。',
        message: '两题答对，说明有些概念还在熟悉中。别急着往前，先看懂错题里的关键点。',
      };
    }
    return {
      title: '别急，从错题里捡回光。',
      message: '这一轮有点难住你了。没关系，先把每一道错题的解析读一遍，再试一组。',
    };
  }

  function createReviewCard(question, index, result) {
    const card = document.createElement('article');
    card.className = 'review-card';
    card.dataset.status = result.correct ? 'correct' : 'wrong';

    const top = document.createElement('header');
    top.className = 'review-top';

    const indexEl = document.createElement('span');
    indexEl.className = 'review-index';
    indexEl.textContent = padNumber(index + 1);
    indexEl.setAttribute('aria-hidden', 'true');

    const heading = document.createElement('div');
    heading.className = 'review-heading';

    const meta = document.createElement('p');
    meta.className = 'review-meta';
    meta.textContent = `${question.category} · ${question.topic}`;

    const title = document.createElement('h3');
    title.className = 'review-title';
    title.textContent = question.title;

    heading.append(meta, title);

    const badge = document.createElement('span');
    badge.className = `review-badge ${result.correct ? 'is-correct' : 'is-wrong'}`;
    badge.textContent = result.correct ? '答对' : '答错';

    top.append(indexEl, heading, badge);

    const body = document.createElement('div');
    body.className = 'review-body';

    const prompt = document.createElement('p');
    prompt.className = 'review-prompt';
    prompt.textContent = question.prompt;
    body.append(prompt);

    if (question.code) {
      const codeBlock = document.createElement('pre');
      codeBlock.className = 'review-code';
      const code = document.createElement('code');
      code.textContent = question.code;
      codeBlock.append(code);
      body.append(codeBlock);
    }

    const options = document.createElement('div');
    options.className = 'review-options';

    question.options.forEach((optionText, optionIndex) => {
      const isCorrect = optionText === result.correctAnswer;
      const isSelected = optionText === state.answers[index];

      const option = document.createElement('div');
      option.className = 'review-option';
      if (isCorrect) option.classList.add('is-correct');
      if (isSelected && !isCorrect) option.classList.add('is-wrong');

      const letter = document.createElement('span');
      letter.className = 'review-letter';
      letter.textContent = LETTERS[optionIndex] || String(optionIndex + 1);
      letter.setAttribute('aria-hidden', 'true');

      const text = document.createElement('span');
      text.className = 'review-option-text';
      text.textContent = optionText;

      option.append(letter, text);

      if (isCorrect || isSelected) {
        const mark = document.createElement('span');
        mark.className = 'review-mark';
        mark.textContent = isCorrect ? '✓' : '×';
        mark.setAttribute('aria-hidden', 'true');
        option.append(mark);
      }

      const note = document.createElement('span');
      note.className = 'sr-only';
      if (isCorrect && isSelected) {
        note.textContent = '，正确答案，也是你的选择';
      } else if (isCorrect) {
        note.textContent = '，正确答案';
      } else if (isSelected) {
        note.textContent = '，你的选择';
      }
      option.append(note);

      options.append(option);
    });

    body.append(options);

    const explanation = document.createElement('div');
    explanation.className = 'review-explanation';

    const label = document.createElement('span');
    label.className = 'explanation-label';
    label.textContent = '解析';

    const explanationText = document.createElement('p');
    explanationText.textContent = result.explanation || '这道题暂时没有附带解析。';

    explanation.append(label, explanationText);
    body.append(explanation);

    card.append(top, body);
    return card;
  }

  function renderReviews() {
    const fragment = document.createDocumentFragment();
    state.questions.forEach((question, index) => {
      fragment.append(createReviewCard(question, index, state.results[index]));
    });
    els.reviewList.replaceChildren(fragment);
  }

  function renderResult() {
    const total = state.questions.length;
    const score = state.score;
    const wrong = total - score;
    const accuracy = Math.round((score / total) * 100);
    const copy = getResultCopy(score);

    els.resultTitle.textContent = copy.title;
    els.resultMessage.textContent = copy.message;
    els.resultNotice.hidden = !state.timedOut;
    els.scoreValue.textContent = String(score);
    els.scoreRing.setAttribute('aria-label', `本次得分 ${score} 分，共 ${total} 分`);
    els.correctStat.textContent = String(score);
    els.wrongStat.textContent = String(wrong);
    els.accuracyStat.textContent = String(accuracy);

    renderReviews();

    els.scoreProgress.style.strokeDasharray = String(RING_CIRCUMFERENCE);
    els.scoreProgress.style.strokeDashoffset = String(RING_CIRCUMFERENCE);
    window.requestAnimationFrame(() => {
      window.requestAnimationFrame(() => {
        els.scoreProgress.style.strokeDashoffset = String(
          RING_CIRCUMFERENCE * (1 - score / total),
        );
      });
    });
  }

  els.optionsList.addEventListener('change', (event) => {
    if (state.submitting || state.submitted) return;

    const input = event.target.closest('.option-input');
    if (!input) return;

    const option = input.closest('.option');
    if (!option) return;

    const optionIndex = Number(option.dataset.index);
    const question = state.questions[state.currentIndex];
    if (!question || !Number.isInteger(optionIndex)) return;

    state.answers[state.currentIndex] = question.options[optionIndex];

    Array.from(els.optionsList.children).forEach((optionElement) => {
      const optionInput = optionElement.querySelector('.option-input');
      optionElement.classList.toggle('is-selected', Boolean(optionInput && optionInput.checked));
    });

    updateProgress();
    updateNavigation();
  });

  els.prevButton.addEventListener('click', () => {
    goToQuestion(state.currentIndex - 1);
  });

  els.nextButton.addEventListener('click', () => {
    if (state.currentIndex === state.questions.length - 1) {
      submitQuiz();
      return;
    }
    goToQuestion(state.currentIndex + 1);
  });

  els.restartButton.addEventListener('click', loadQuiz);
  els.reloadQuiz.addEventListener('click', loadQuiz);

  loadQuiz();
})();
