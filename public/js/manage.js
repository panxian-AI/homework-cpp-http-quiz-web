(() => {
  'use strict';

  const els = {
    apiBase: document.getElementById('apiBase'),
    apiKey: document.getElementById('apiKey'),
    genModel: document.getElementById('genModel'),
    reviewModel: document.getElementById('reviewModel'),
    modelOptions: document.getElementById('modelOptions'),
    loadModels: document.getElementById('loadModels'),
    configStatus: document.getElementById('configStatus'),
    topic: document.getElementById('topic'),
    count: document.getElementById('count'),
    generate: document.getElementById('generate'),
    genStatus: document.getElementById('genStatus'),
    stageLog: document.getElementById('stageLog'),
    bankSummary: document.getElementById('bankSummary'),
    previewSection: document.getElementById('previewSection'),
    reviewBanner: document.getElementById('reviewBanner'),
    reviewReason: document.getElementById('reviewReason'),
    previewList: document.getElementById('previewList'),
    approve: document.getElementById('approve'),
    regenerate: document.getElementById('regenerate'),
    previewStatus: document.getElementById('previewStatus'),
    aiList: document.getElementById('aiList'),
  };

  // 仅存于内存；刷新页面即清空，绝不写 localStorage / 仓库。
  let pendingQuestions = [];
  let busy = false;

  const GEN_SYSTEM = [
    '你是 C++ 与算法的出题助手。只输出一个 JSON 数组，不要 markdown 代码块，不要解释。',
    '数组里每个元素是一道单选题，字段固定为：id,title,category,topic,difficulty,prompt,code,options,correctIndex,explanation。',
    'id 用英文小写连字符且带 ai- 前缀，例如 ai-two-pointer-basic；同一批内 id 互不相同，且要能体现主题，避免与常见内置题 id（如 two-sum）冲突。',
    'category 取“算法基础”或“C++ 通识”；difficulty 取“入门”或“简单”。',
    'prompt 是题干问题；code 可为空字符串或一段简短 C++ 代码（用 \\n 换行）。',
    'options 必须恰好 4 个互不相同、非空的字符串；correctIndex 是正确选项在 options 中的原始下标（0-3）。',
    'explanation 用中文解释为什么正确、其余为什么错。题目难度控制在力扣简单或 C++ 通识。',
    '数组长度必须恰好等于用户要求的数量，不要多也不要少。',
  ].join('\n');

  const REVIEW_SYSTEM = [
    '你是题目审查员。检查数组中每道题是否：结构完整、4 个选项互不重复、correctIndex 指向真正正确的选项、解释与答案一致、难度适合入门。',
    '只输出一个 JSON 对象，不要 markdown 代码块：{"pass": 布尔值, "reason": "简短中文理由", "questions": 审查/修正后的完整题目数组}。',
    '全部正确时 pass 为 true，questions 原样返回数组；任一题有问题时 pass 为 false，questions 返回修正后的完整数组（长度与输入一致）。',
  ].join('\n');

  function setStatus(el, text, isError = false) {
    el.textContent = text;
    el.classList.toggle('is-error', Boolean(isError));
  }

  function logStage(text) {
    const item = document.createElement('li');
    item.textContent = text;
    els.stageLog.appendChild(item);
  }

  function endpoint(path) {
    const base = els.apiBase.value.trim().replace(/\/+$/, '');
    return base + path;
  }

  function authHeaders() {
    return {
      Authorization: 'Bearer ' + els.apiKey.value.trim(),
      'Content-Type': 'application/json',
    };
  }

  function extractJson(text, expectArray) {
    if (typeof text !== 'string') {
      throw new Error('接口未返回文本');
    }
    let cleaned = text.trim();
    if (cleaned.startsWith('```')) {
      cleaned = cleaned.replace(/^```[a-zA-Z]*\s*/, '').replace(/```\s*$/, '');
    }
    const open = expectArray ? '[' : '{';
    const close = expectArray ? ']' : '}';
    const start = cleaned.indexOf(open);
    const end = cleaned.lastIndexOf(close);
    if (start < 0 || end <= start) {
      throw new Error('无法从返回内容中解析 JSON');
    }
    return JSON.parse(cleaned.slice(start, end + 1));
  }

  async function chat(model, system, user) {
    const response = await fetch(endpoint('/chat/completions'), {
      method: 'POST',
      headers: authHeaders(),
      body: JSON.stringify({
        model,
        messages: [
          { role: 'system', content: system },
          { role: 'user', content: user },
        ],
        temperature: 0.7,
      }),
    });
    const raw = await response.text();
    let payload;
    try {
      payload = JSON.parse(raw);
    } catch (_) {
      throw new Error('接口返回不是 JSON（HTTP ' + response.status + '）');
    }
    if (!response.ok) {
      throw new Error(payload.error?.message || ('HTTP ' + response.status));
    }
    const content = payload.choices?.[0]?.message?.content;
    if (!content) {
      throw new Error('接口没有返回内容');
    }
    return content;
  }

  function validateShape(q) {
    if (!q || typeof q !== 'object') return '题目不是对象';
    if (!q.id || !q.title || !q.prompt || !q.explanation) return '缺少必填字段';
    if (!Array.isArray(q.options) || q.options.length !== 4) return '选项必须恰好 4 个';
    if (new Set(q.options).size !== 4) return '选项不能重复';
    if (!Number.isInteger(q.correctIndex) || q.correctIndex < 0 || q.correctIndex > 3) {
      return '正确答案下标不合法';
    }
    return null;
  }

  function readCount() {
    const raw = Number.parseInt(els.count.value, 10);
    if (!Number.isFinite(raw) || raw < 1 || raw > 10) {
      return null;
    }
    return raw;
  }

  async function loadModels() {
    if (busy) return;
    if (!els.apiKey.value.trim()) {
      setStatus(els.configStatus, '请先填写 API Key', true);
      return;
    }
    busy = true;
    els.loadModels.disabled = true;
    setStatus(els.configStatus, '正在获取模型列表…');
    try {
      const response = await fetch(endpoint('/models'), {
        method: 'GET',
        headers: { Authorization: 'Bearer ' + els.apiKey.value.trim() },
      });
      const raw = await response.text();
      let payload;
      try {
        payload = JSON.parse(raw);
      } catch (_) {
        throw new Error('模型列表返回不是 JSON（HTTP ' + response.status + '）');
      }
      if (!response.ok) {
        throw new Error(payload.error?.message || ('HTTP ' + response.status));
      }
      const ids = (payload.data || []).map((m) => m.id).filter(Boolean);
      els.modelOptions.replaceChildren();
      ids.forEach((id) => {
        const option = document.createElement('option');
        option.value = id;
        els.modelOptions.appendChild(option);
      });
      setStatus(els.configStatus, ids.length ? ('已获取 ' + ids.length + ' 个模型，可在输入框下拉选择') : '接口未返回模型');
    } catch (error) {
      setStatus(els.configStatus, '获取失败：' + error.message, true);
    } finally {
      busy = false;
      els.loadModels.disabled = false;
    }
  }

  function buildPreviewCard(q, index) {
    const card = document.createElement('article');
    card.className = 'question-card manage-preview';

    const cat = document.createElement('p');
    cat.className = 'eyebrow';
    cat.textContent = '题目 ' + (index + 1) + ' · ' + [q.category, q.topic, q.difficulty].filter(Boolean).join(' · ');
    card.appendChild(cat);

    const title = document.createElement('h3');
    title.textContent = q.title;
    card.appendChild(title);

    const prompt = document.createElement('p');
    prompt.className = 'manage-prompt';
    prompt.textContent = q.prompt;
    card.appendChild(prompt);

    if (q.code) {
      const code = document.createElement('pre');
      code.className = 'question-code';
      code.textContent = q.code;
      card.appendChild(code);
    }

    const list = document.createElement('ul');
    list.className = 'preview-options';
    q.options.forEach((option, i) => {
      const li = document.createElement('li');
      const letter = document.createElement('span');
      letter.className = 'preview-letter';
      letter.textContent = String.fromCharCode(65 + i);
      const text = document.createElement('span');
      text.textContent = option;
      li.append(letter, text);
      if (i === q.correctIndex) {
        li.classList.add('is-correct');
      }
      list.appendChild(li);
    });
    card.appendChild(list);

    const explanation = document.createElement('p');
    explanation.className = 'manage-prompt';
    explanation.textContent = '解析：' + q.explanation;
    card.appendChild(explanation);

    return card;
  }

  function renderPreview(questions, review) {
    els.reviewBanner.textContent = review.pass
      ? ('审查通过 · ' + questions.length + ' 道题')
      : ('审查发现问题，已自动修正 · ' + questions.length + ' 道题');
    els.reviewBanner.classList.toggle('is-fixed', !review.pass);
    els.reviewReason.textContent = review.reason || '';
    els.previewList.replaceChildren();
    questions.forEach((q, index) => els.previewList.appendChild(buildPreviewCard(q, index)));
    els.previewSection.hidden = false;
  }

  async function generate() {
    if (busy) return;
    if (!els.apiKey.value.trim()) {
      setStatus(els.genStatus, '请先填写 API Key', true);
      return;
    }
    if (!els.topic.value.trim()) {
      setStatus(els.genStatus, '请填写题目主题', true);
      return;
    }
    if (!els.genModel.value.trim() || !els.reviewModel.value.trim()) {
      setStatus(els.genStatus, '请先填写出题模型与审查模型（可点“获取模型列表”选取）', true);
      return;
    }
    const count = readCount();
    if (!count) {
      setStatus(els.genStatus, '出题数量需为 1~10 的整数', true);
      return;
    }

    busy = true;
    els.generate.disabled = true;
    els.regenerate.disabled = true;
    els.stageLog.replaceChildren();
    pendingQuestions = [];
    els.previewSection.hidden = true;
    setStatus(els.genStatus, '正在生成 ' + count + ' 道题…');
    logStage('步骤 1/3：出题模型正在生成 ' + count + ' 道题');

    try {
      const genText = await chat(
        els.genModel.value.trim(),
        GEN_SYSTEM,
        '题目主题：' + els.topic.value.trim() + '\n需要题目数量：' + count
      );
      const generated = extractJson(genText, true);
      if (!Array.isArray(generated) || generated.length !== count) {
        throw new Error('生成数量不符：需要 ' + count + ' 道，实际 ' + (Array.isArray(generated) ? generated.length : 0) + ' 道');
      }
      for (let i = 0; i < generated.length; ++i) {
        const shapeError = validateShape(generated[i]);
        if (shapeError) {
          throw new Error('第 ' + (i + 1) + ' 道题不合规：' + shapeError);
        }
      }
      logStage('步骤 2/3：' + count + ' 道题生成完毕，交给审查模型');
      setStatus(els.genStatus, '正在审查 ' + count + ' 道题…');

      const reviewText = await chat(
        els.reviewModel.value.trim(),
        REVIEW_SYSTEM,
        JSON.stringify(generated)
      );
      const review = extractJson(reviewText, false);
      let fixed = generated;
      if (Array.isArray(review.questions) && review.questions.length === count &&
          review.questions.every((q) => !validateShape(q))) {
        fixed = review.questions;
      } else if (review.pass !== true) {
        throw new Error('审查返回结果不合法');
      }
      const finalReview = { pass: Boolean(review.pass), reason: review.reason || '' };
      logStage('步骤 3/3：审查完成，' + (finalReview.pass ? '全部通过' : '已修正'));
      renderPreview(fixed, finalReview);
      pendingQuestions = fixed;
      setStatus(els.genStatus, '审查完成，请确认是否入库');
    } catch (error) {
      setStatus(els.genStatus, '出题失败：' + error.message, true);
      logStage('失败：' + error.message);
    } finally {
      busy = false;
      els.generate.disabled = false;
      els.regenerate.disabled = false;
    }
  }

  async function approve() {
    if (busy || !pendingQuestions.length) return;
    busy = true;
    els.approve.disabled = true;
    setStatus(els.previewStatus, '正在入库 ' + pendingQuestions.length + ' 道题…');
    try {
      let bankSize = 0;
      for (const q of pendingQuestions) {
        const response = await fetch('/api/questions', {
          method: 'POST',
          headers: { 'Content-Type': 'application/json' },
          body: JSON.stringify(q),
        });
        const payload = await response.json();
        if (!response.ok) {
          throw new Error('《' + q.title + '》入库失败：' + (payload.error || ('HTTP ' + response.status)));
        }
        bankSize = payload.bankSize;
      }
      setStatus(els.previewStatus, '已入库 ' + pendingQuestions.length + ' 道题，题库现有 ' + bankSize + ' 题');
      pendingQuestions = [];
      els.previewSection.hidden = true;
      await loadBank();
      await loadList();
    } catch (error) {
      setStatus(els.previewStatus, '入库失败：' + error.message, true);
    } finally {
      busy = false;
      els.approve.disabled = false;
    }
  }

  async function loadBank() {
    try {
      const response = await fetch('/api/questions');
      const payload = await response.json();
      els.bankSummary.textContent =
        '题库共 ' + payload.bankSize + ' 题（内置 ' + payload.builtIn + ' · AI 入库 ' + payload.aiCount + '）';
    } catch (_) {
      els.bankSummary.textContent = '题库统计暂不可用';
    }
  }

  async function loadList() {
    try {
      const response = await fetch('/api/questions');
      const payload = await response.json();
      els.aiList.replaceChildren();
      const questions = payload.questions || [];
      if (!questions.length) {
        const empty = document.createElement('li');
        empty.className = 'ai-empty';
        empty.textContent = '还没有 AI 入库的题目。生成一题并通过审查后点“确认全部入库”。';
        els.aiList.appendChild(empty);
        return;
      }
      questions.forEach((q) => {
        const li = document.createElement('li');
        li.className = 'ai-item';
        const info = document.createElement('div');
        const title = document.createElement('strong');
        title.textContent = q.title;
        const meta = document.createElement('span');
        meta.textContent = q.id + ' · ' + [q.category, q.topic].filter(Boolean).join(' / ');
        info.append(title, meta);
        const remove = document.createElement('button');
        remove.className = 'button button--ghost button--small';
        remove.type = 'button';
        remove.textContent = '移除';
        remove.addEventListener('click', () => removeQuestion(q.id));
        li.append(info, remove);
        els.aiList.appendChild(li);
      });
    } catch (_) {
      els.aiList.replaceChildren();
      const empty = document.createElement('li');
      empty.className = 'ai-empty';
      empty.textContent = '题库列表暂不可用';
      els.aiList.appendChild(empty);
    }
  }

  async function removeQuestion(id) {
    if (busy) return;
    busy = true;
    try {
      const response = await fetch('/api/questions?id=' + encodeURIComponent(id), {
        method: 'DELETE',
      });
      if (!response.ok) {
        throw new Error('HTTP ' + response.status);
      }
      await loadBank();
      await loadList();
    } catch (error) {
      setStatus(els.genStatus, '移除失败：' + error.message, true);
    } finally {
      busy = false;
    }
  }

  els.loadModels.addEventListener('click', loadModels);
  els.generate.addEventListener('click', generate);
  els.regenerate.addEventListener('click', generate);
  els.approve.addEventListener('click', approve);

  loadBank();
  loadList();
})();
