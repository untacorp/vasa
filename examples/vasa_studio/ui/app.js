import {
  get_snapshot,
  update_draft,
  new_document,
  request_open_file,
  request_save_file,
  request_open_folder,
  clipboard_copy,
  clipboard_paste,
  control_window,
  onWorkspaceStateEvent,
} from "./vasa_api.js";

const titleInput = document.getElementById("doc-title");
const editor = document.getElementById("editor");
const dirtyPill = document.getElementById("dirty-pill");
const statusMsg = document.getElementById("status-msg");
const inspectorBadge = document.getElementById("inspector-badge");
const btnTop = document.getElementById("win-top");

let alwaysOnTop = false;
let lastSeq = 0;
let lastDocEpoch = 0;

function applyState(st, syncEditorText) {
  lastSeq = st.seq || lastSeq;
  if (typeof st.doc_epoch === "number") {
    lastDocEpoch = st.doc_epoch;
  }
  if (syncEditorText) {
    if (titleInput.value !== st.doc_title) titleInput.value = st.doc_title;
    if (editor.value !== st.body) editor.value = st.body;
  }
  dirtyPill.textContent = st.dirty ? "unsaved" : "clean";
  dirtyPill.className = st.dirty ? "pill dirty" : "pill";
  document.getElementById("m-chars").textContent = String(st.chars);
  document.getElementById("m-words").textContent = String(st.words);
  document.getElementById("m-lines").textContent = String(st.lines);
  document.getElementById("m-seq").textContent = String(st.seq);
  document.getElementById("p-file").textContent = st.active_path || "—";
  document.getElementById("p-folder").textContent = st.last_folder || "—";
  if (typeof st.app_data_dir === "string") {
    document.getElementById("p-data").textContent = st.app_data_dir || "—";
  }
  if (typeof st.app_config_dir === "string") {
    document.getElementById("p-config").textContent = st.app_config_dir || "—";
  }
  document.getElementById("clip-preview").textContent = st.clipboard_preview ?? "(empty)";
  alwaysOnTop = !!st.always_on_top;
  btnTop.textContent = alwaysOnTop ? "Always on Top: On" : "Always on Top: Off";
  btnTop.setAttribute("aria-pressed", alwaysOnTop ? "true" : "false");
  btnTop.className = alwaysOnTop ? "chip active" : "chip";
  inspectorBadge.textContent = st.inspector_open ? "Inspector: Open" : "Inspector: Closed";
}

async function runAction(fn, label) {
  try {
    return await fn();
  } catch (err) {
    statusMsg.textContent = `${label} error: ${err.message}`;
    return null;
  }
}

async function pushDraft() {
  const snap = await runAction(() => update_draft({ title: titleInput.value, body: editor.value }), "Sync");
  if (snap) {
    applyState(snap, false);
    statusMsg.textContent = `Synced #${snap.seq}`;
  }
}

let draftTimer = null;
function scheduleDraftPush() {
  clearTimeout(draftTimer);
  draftTimer = setTimeout(pushDraft, 90);
}

editor.addEventListener("input", scheduleDraftPush);
titleInput.addEventListener("input", scheduleDraftPush);

document.getElementById("btn-new").addEventListener("click", async () => {
  clearTimeout(draftTimer);
  const snap = await runAction(new_document, "New document");
  if (snap) {
    applyState(snap, true);
    statusMsg.textContent = "Started new document";
  }
});

document.getElementById("btn-open").addEventListener("click", async () => {
  clearTimeout(draftTimer);
  statusMsg.textContent = "Waiting for OS Open dialog...";
  await runAction(request_open_file, "Open");
});

document.getElementById("btn-save").addEventListener("click", async () => {
  clearTimeout(draftTimer);
  await pushDraft();
  statusMsg.textContent = "Waiting for OS Save dialog...";
  await runAction(request_save_file, "Save");
});

document.getElementById("btn-folder").addEventListener("click", async () => {
  statusMsg.textContent = "Waiting for OS Folder picker...";
  await runAction(request_open_folder, "Folder");
});

document.getElementById("btn-inspector").addEventListener("click", async () => {
  await runAction(() => control_window({ action: "toggle_inspector", flag: false }), "Inspector");
});

document.getElementById("win-center").addEventListener("click", () => runAction(() => control_window({ action: "center", flag: false }), "Center"));
document.getElementById("win-max").addEventListener("click", () => runAction(() => control_window({ action: "maximize", flag: false }), "Maximize"));
document.getElementById("win-unmax").addEventListener("click", () => runAction(() => control_window({ action: "unmaximize", flag: false }), "Restore"));
document.getElementById("win-min").addEventListener("click", () => runAction(() => control_window({ action: "minimize", flag: false }), "Minimize"));
btnTop.addEventListener("click", () => runAction(() => control_window({ action: "always_on_top", flag: !alwaysOnTop }), "Always-on-top"));

document.getElementById("clip-copy").addEventListener("click", async () => {
  const ok = await runAction(() => clipboard_copy({ text: editor.value }), "Copy");
  if (ok !== null) statusMsg.textContent = "Copied draft to OS clipboard";
});

document.getElementById("clip-paste").addEventListener("click", async () => {
  clearTimeout(draftTimer);
  const ok = await runAction(clipboard_paste, "Paste");
  if (ok !== null) statusMsg.textContent = "Requested OS clipboard paste";
});

onWorkspaceStateEvent((ev) => {
  const focusedInEditor = document.activeElement === editor || document.activeElement === titleInput;
  const epochChanged = typeof ev.doc_epoch === "number" && ev.doc_epoch !== lastDocEpoch;
  if (epochChanged) clearTimeout(draftTimer);
  applyState(ev, epochChanged || !focusedInEditor);
  statusMsg.textContent = `Host event #${ev.seq}`;
});

(async () => {
  const snap = await runAction(get_snapshot, "Init");
  if (snap) applyState(snap, true);
})();
