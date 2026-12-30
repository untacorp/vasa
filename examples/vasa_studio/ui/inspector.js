import {
  get_snapshot,
  get_logs,
  clear_logs,
  control_window,
  onWorkspaceStateEvent,
  onTelemetryLogEvent,
} from "./vasa_api.js";

const listEl = document.getElementById("log-list");
const filterEl = document.getElementById("log-filter");
const logs = [];
const seenSeqs = new Set();

function pushUniqueLog(item) {
  if (!item || typeof item.seq !== "number" || seenSeqs.has(item.seq)) {
    return false;
  }
  seenSeqs.add(item.seq);
  logs.push(item);
  logs.sort((a, b) => a.seq - b.seq);
  while (logs.length > 200) {
    const dropped = logs.shift();
    if (dropped) seenSeqs.delete(dropped.seq);
  }
  return true;
}

function renderMetrics(st) {
  document.getElementById("i-chars").textContent = String(st.chars);
  document.getElementById("i-words").textContent = String(st.words);
  document.getElementById("i-lines").textContent = String(st.lines);
  document.getElementById("i-dirty").textContent = st.dirty ? "yes" : "no";
  document.getElementById("i-title").textContent = st.doc_title || "Untitled.md";
  document.getElementById("i-top").textContent = String(!!st.always_on_top);
  document.getElementById("i-clip").textContent = st.clipboard_preview ?? "(empty)";
}

function renderLogs() {
  const q = filterEl.value.trim().toLowerCase();
  listEl.innerHTML = "";
  const slice = logs.slice(-80).reverse();
  for (const item of slice) {
    const hay = `${item.kind} ${item.window_tag} ${item.detail}`.toLowerCase();
    if (q && !hay.includes(q)) continue;
    const li = document.createElement("li");
    li.className = "log-row";
    const s1 = document.createElement("span");
    s1.className = "seq";
    s1.textContent = `#${item.seq}`;
    const s2 = document.createElement("span");
    s2.className = "win";
    s2.textContent = `[${item.window_tag}]`;
    const s3 = document.createElement("span");
    s3.className = "kind";
    s3.textContent = item.kind;
    const s4 = document.createElement("span");
    s4.textContent = item.detail;
    li.append(s1, s2, s3, s4);
    listEl.appendChild(li);
  }
}

filterEl.addEventListener("input", renderLogs);
document.getElementById("btn-focus-main").addEventListener("click", async () => {
  try {
    await control_window({ action: "focus_main", flag: false });
  } catch (_err) {}
});
document.getElementById("btn-clear-logs").addEventListener("click", async () => {
  try {
    const remaining = await clear_logs();
    logs.length = 0;
    seenSeqs.clear();
    for (const r of remaining) pushUniqueLog(r);
    renderLogs();
  } catch (_err) {}
});

onWorkspaceStateEvent(renderMetrics);
onTelemetryLogEvent((ev) => {
  if (pushUniqueLog(ev)) renderLogs();
});

(async () => {
  try {
    const [snap, initialLogs] = await Promise.all([get_snapshot(), get_logs()]);
    renderMetrics(snap);
    for (const item of initialLogs) pushUniqueLog(item);
    renderLogs();
  } catch (_err) {}
})();
