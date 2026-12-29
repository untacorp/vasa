import { greet, ping } from "./vasa_api.js";

const out = document.getElementById("out");
const input = document.getElementById("name-input");

async function runGreet() {
  try {
    const reply = await greet({ name: input.value || "Desktop UI" });
    out.textContent = `${reply.message} (${reply.runtime})`;
  } catch (err) {
    out.textContent = `Error: ${err.message}`;
  }
}

document.getElementById("greet-btn").addEventListener("click", runGreet);
document.getElementById("ping-btn").addEventListener("click", async () => {
  try {
    const res = await ping();
    out.textContent = `ping -> ${res}`;
  } catch (err) {
    out.textContent = `Error: ${err.message}`;
  }
});
