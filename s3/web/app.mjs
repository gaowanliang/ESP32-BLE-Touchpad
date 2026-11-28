import {wakeCommand, toHex, encodePayload, decodeStatus} from './protocol.mjs';

const byId = id => document.getElementById(id);
const connect = byId('connect');
const portSelect = byId('port');
const form = byId('send-form');
const payload = byId('payload');
const log = byId('log');
const stamp = () => new Date().toLocaleTimeString('zh-CN', {hour12: false});
const statusFields = {
  battery: '', voltage: '电池端电压', power: '', 'power-detail': 'USB 检测',
  screen: '', page: '显示页面', pad: '', hid: '鼠标 HID', brightness: '', sensitivity: '',
  scroll: '', gestures: '', drag: '', packets: '', errors: '', reports: '', raw: '',
};
const pages = ['状态', '设置', '编辑', '蓝牙配对', '配对记录', 'USB 电池动画'];
const brightness = ['25%', '45%', '70%', '100%'];
const sensitivity = ['低', '正常', '高'];
const drag = ['三指拖动', '单指轻点拖动', '机械按压'];
let port;
let busy = false;
let queuedPayload;
let lastReadError = '';

function writeField(id, value) {
  byId(id).textContent = value ?? '—';
}

function notice(message, error = false) {
  byId('notice').textContent = message;
  byId('notice').dataset.error = String(error);
}

function updateControls() {
  const connected = Boolean(port);
  const state = byId('connection-state');
  state.textContent = connected ? '已连接' : busy ? '处理中' : '未连接';
  state.dataset.state = connected ? 'connected' : 'idle';
  connect.textContent = connected ? '断开 USB' : '连接 USB';
  connect.disabled = busy || (!connected && !portSelect.value);
  byId('scan').disabled = busy || connected;
  portSelect.disabled = busy || connected;
  byId('refresh').disabled = !connected || busy;
  byId('wake').disabled = !connected || busy;
  byId('send').disabled = !connected || busy || !queuedPayload?.length;
}

function checkPayload() {
  const format = form.elements.namedItem('format').value;
  payload.placeholder = format === 'hex' ? '输入十六进制，例如 74' : '输入命令，例如 t';
  try {
    queuedPayload = encodePayload(payload.value, format);
    writeField('byte-count', `${queuedPayload.length} 字节`);
    payload.setAttribute('aria-invalid', 'false');
  } catch (error) {
    queuedPayload = undefined;
    writeField('byte-count', error.message);
    payload.setAttribute('aria-invalid', 'true');
  }
  updateControls();
}

function logEvent(kind, message) {
  const item = document.createElement('li');
  const time = document.createElement('time');
  const tag = document.createElement('span');
  const text = document.createElement('span');
  time.textContent = stamp();
  tag.className = 'tag';
  tag.textContent = kind;
  text.textContent = message;
  item.append(time, tag, text);
  log.prepend(item);
  if (log.children.length > 60) log.lastElementChild.remove();
  byId('empty-log').hidden = true;
}

function clearSnapshot() {
  for (const [id, fallback] of Object.entries(statusFields)) writeField(id, fallback || null);
  byId('battery-bar').value = 0;
  writeField('updated', '连接后自动刷新');
}

function showSnapshot(state) {
  const ui = state.ui;
  writeField('battery', ui?.battery != null ? `${ui.battery}%` : null);
  byId('battery-bar').value = ui?.battery ?? 0;
  writeField('voltage', ui?.millivolts ? `${(ui.millivolts / 1000).toFixed(3)} V · 电池端估算` : '电池端电压');
  writeField('power', ui ? (ui.externalPower ? 'USB 已接入' : '未检测到 USB') : null);
  writeField('power-detail', ui?.usbHost ? '电脑 USB 数据连接' : '设备的供电检测状态');
  writeField('screen', ui ? (ui.screen ? '亮屏' : '休眠') : null);
  writeField('page', ui?.screen ? (pages[ui.page] ?? `页面 ${ui.page}`) : '显示页面');
  writeField('pad', state.padReady ? '已就绪' : '未就绪');
  writeField('hid', state.hidReady ? '鼠标 HID 已启用' : '鼠标 HID 未启用');
  writeField('brightness', brightness[ui?.brightness]);
  writeField('sensitivity', sensitivity[ui?.sensitivity]);
  writeField('scroll', ui ? (ui.reverseScroll ? '反向' : '标准') : null);
  writeField('gestures', ui ? (ui.gestures ? '开启' : '关闭') : null);
  writeField('drag', drag[state.drag]);
  writeField('packets', state.packets);
  writeField('errors', `${state.badFrames} / ${state.receiveDrops} / ${state.hidDrops}`);
  writeField('reports', state.reports);
  writeField('raw', state.raw);
  writeField('updated', `${stamp()} 更新 · 自动读取`);
}

async function api(path, body) {
  const headers = {'X-S3-Console': '1'};
  const options = {headers, cache: 'no-store'};
  if (body !== undefined) {
    headers['Content-Type'] = 'application/json';
    options.method = 'POST';
    options.body = JSON.stringify(body);
  }
  const response = await fetch(`/api/${path}`, options);
  if (!response.headers.get('Content-Type')?.includes('application/json')) {
    throw new Error('本地 USB 服务未启动，或仍是蓝牙版。');
  }
  const value = await response.json();
  if (!response.ok) {
    const error = new Error(value.error);
    error.status = response.status;
    throw error;
  }
  return value;
}

function showFrame(value, logResult) {
  const bytes = encodePayload(value.frame, 'hex');
  showSnapshot(decodeStatus(new DataView(bytes.buffer)));
  if (lastReadError && byId('notice').dataset.error === 'true') {
    notice(`已连接 ${port}，状态每 2 秒刷新。`);
  }
  lastReadError = '';
  if (logResult) logEvent('RX', `${bytes.length} 字节 · 状态包`);
}

async function readSnapshot(logResult = false) {
  showFrame(await api('status'), logResult);
}

function forgetPort() {
  port = undefined;
  lastReadError = '';
  clearSnapshot();
}

async function scanPorts(resume = false) {
  if (busy) return;
  busy = true;
  updateControls();
  try {
    const devices = await api('ports');
    const previous = portSelect.value;
    portSelect.replaceChildren(...devices.ports.map(name => new Option(name, name)));
    if (!devices.ports.length) portSelect.add(new Option('未检测到串口', ''));
    if (devices.ports.includes(previous)) portSelect.value = previous;
    if (resume && devices.connected) {
      await readSnapshot();
      port = devices.connected;
      portSelect.value = port;
      notice(`已连接 ${port}，状态每 2 秒刷新。`);
    } else if (!port) {
      notice(devices.ports.length ? '选择触摸板的串口，再点击「连接 USB」。'
        : '未检测到触摸板。用 USB 数据线连接电脑，然后扫描串口。');
    }
  } catch (error) {
    notice(error.message, true);
  } finally {
    busy = false;
    updateControls();
  }
}

async function toggleConnection() {
  if (busy || (!port && !portSelect.value)) return;
  busy = true;
  updateControls();
  try {
    if (port) {
      await api('disconnect', {});
      logEvent('USB', `已断开 ${port}`);
      forgetPort();
      notice('网页串口已断开。');
    } else {
      const selected = portSelect.value;
      notice(`正在连接 ${selected}。`);
      const initial = await api('connect', {port: selected});
      port = initial.port;
      logEvent('USB', `已连接 ${port}`);
      showFrame(initial, true);
      notice(`已连接 ${port}，状态每 2 秒刷新。`);
    }
  } catch (error) {
    notice(error.message, true);
    logEvent('错误', error.message);
  } finally {
    busy = false;
    updateControls();
  }
}

async function run(operation, automatic = false) {
  if (!port || busy) return;
  busy = true;
  updateControls();
  try {
    await operation();
  } catch (error) {
    if (error.status === 409 || error.status === 503) {
      forgetPort();
      notice(error.message, true);
      logEvent('USB', '串口已失去连接');
    } else if (!automatic || lastReadError !== error.message) {
      lastReadError = error.message;
      logEvent('错误', error.message);
      if (automatic) writeField('updated', '自动读取暂时失败 · 等待重试');
      else notice(error.message, true);
    }
  } finally {
    busy = false;
    updateControls();
  }
}

function send(bytes) {
  if (!bytes?.length) return;
  return run(async () => {
    const hex = toHex(bytes);
    const result = await api('send', {hex});
    if (result.written !== bytes.length) {
      throw new Error(`串口写入了 ${result.written} / ${bytes.length} 字节。`);
    }
    logEvent('TX', `${bytes.length} 字节 · ${hex} · 已写入串口`);
    if (result.response) logEvent('RX', result.response);
    notice('数据已写入 USB 串口。');
    if (bytes.length === 1 && bytes[0] === wakeCommand[0]) await readSnapshot();
  });
}

connect.addEventListener('click', toggleConnection);
byId('scan').addEventListener('click', () => scanPorts());
portSelect.addEventListener('change', updateControls);
byId('refresh').addEventListener('click', () => run(() => readSnapshot(true)));
byId('wake').addEventListener('click', () => send(wakeCommand));
form.addEventListener('submit', event => { event.preventDefault(); send(queuedPayload); });
form.addEventListener('change', checkPayload);
payload.addEventListener('input', checkPayload);
byId('clear').addEventListener('click', () => { log.replaceChildren(); byId('empty-log').hidden = false; });
window.setInterval(() => {
  if (!document.hidden) run(() => readSnapshot(), true);
}, 2000);

checkPayload();
scanPorts(true);
