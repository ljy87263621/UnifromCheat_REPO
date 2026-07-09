import { readFileSync } from "node:fs";

const trainerSource = readFileSync(new URL("../src/data/trainer.ts", import.meta.url), "utf8");
const appSource = readFileSync(new URL("../src/App.vue", import.meta.url), "utf8");

const hooksBlock = trainerSource.match(/export const hooks:[\s\S]+?export const resources:/)?.[0] ?? "";
const hookIds = [...hooksBlock.matchAll(/id:\s*"([^"]+)"/g)].map((match) => match[1]);
const expectedVisibleHooks = ["init", "wood", "stone", "iron", "research_instant"];

for (const hookId of expectedVisibleHooks) {
  if (!hookIds.includes(hookId)) {
    throw new Error(`initial hook list is missing ${hookId}`);
  }
}

for (const hiddenHookId of ["research_read", "crystal", "coin"]) {
  if (hookIds.includes(hiddenHookId)) {
    throw new Error(`initial hook list should not expose ${hiddenHookId}`);
  }
}

for (const forbiddenSnippet of [
  'value="research_read"',
  "readProgress",
  "writeResearch",
  "runResearchHookTest",
  "runResearchWriteTest",
]) {
  if (appSource.includes(forbiddenSnippet)) {
    throw new Error(`research progress UI still references ${forbiddenSnippet}`);
  }
}

for (const requiredSnippet of [
  'import { invoke } from "@tauri-apps/api/core"',
  "async function ensureBridgeRuntime",
  'invoke<string>("ensure_bridge")',
  "Bridge runtime command skipped",
  "onMounted",
  "async function autoInitialize",
  "void ensureBridgeRuntime()",
  "await bridgeApi.definition()",
  "await bridgeApi.attach()",
  "await enableResourceCaptures()",
  "onMounted(() =>",
]) {
  if (!appSource.includes(requiredSnippet)) {
    throw new Error(`startup auto-initialize flow is missing ${requiredSnippet}`);
  }
}

if (!appSource.includes("bridgeApi.setHook(hookId, enabled)") || !appSource.includes("await setResourceCaptures(true)")) {
  throw new Error("startup auto-initialize flow must enable resource capture hooks");
}

const autoInitializeBlock = appSource.match(/async function autoInitialize\(\)[\s\S]+?\n}\n/)?.[0] ?? "";
if (autoInitializeBlock.includes('bridgeApi.setHook("research_instant", true)')) {
  throw new Error("startup auto-initialize flow must not enable instant research");
}

for (const requiredSnippet of [
  "visibleHooks",
  "resourceInitHook",
  'v-for="hook in visibleHooks"',
  "async function setResourceCaptures",
  "toggleVisibleHook",
  "status-inline",
]) {
  if (!appSource.includes(requiredSnippet)) {
    throw new Error(`streamlined UI is missing ${requiredSnippet}`);
  }
}

for (const forbiddenSnippet of [
  'v-for="hook in hooks"',
  '{{ t("module") }}',
  "sidebar-status",
  "__TAURI_INTERNALS__",
  '<button class="primary-action" @click="toggleInstantResearch"',
]) {
  if (appSource.includes(forbiddenSnippet)) {
    throw new Error(`streamlined UI still contains ${forbiddenSnippet}`);
  }
}

console.log("UI definition surface is aligned.");
