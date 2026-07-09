<script setup lang="ts">
import { computed, onMounted, ref } from "vue";
import {
  Activity,
  Bolt,
  CheckCircle2,
  Circle,
  Cpu,
  FlaskConical,
  Languages,
  Moon,
  PlugZap,
  Power,
  RotateCcw,
  ScrollText,
  Search,
  Sun,
  TerminalSquare,
  XCircle,
  Zap,
} from "lucide-vue-next";
import {
  type AdapterMode,
  type ConnectionState,
  type HookItem,
  type Locale,
  type LogEntry,
  type ResourceItem,
  type ThemeMode,
  hooks as initialHooks,
  locales,
  nowStamp,
  processInfo as initialProcessInfo,
  resources as initialResources,
} from "./data/trainer";
import { bridgeAddress, bridgeApi, type BridgeDefinition, type BridgeStatus } from "./data/bridge";
import { invoke } from "@tauri-apps/api/core";

const locale = ref<Locale>("zh-CN");
const theme = ref<ThemeMode>("dark");
const connection = ref<ConnectionState>("detached");
const adapterMode = ref<AdapterMode>("mock");
const activeView = ref<"overview" | "hooks" | "resources" | "research" | "test" | "logs">("overview");
const testResourceId = ref("food");
const testWriteValue = ref(9999);
const resourceHookIds = ["init", "wood", "stone", "iron"];
const testResults = ref<Record<string, "pending" | "pass" | "fail">>({
  bridge: "pending",
  attach: "pending",
  init: "pending",
  resourceRead: "pending",
  resourceWrite: "pending",
  instantResearch: "pending",
});
const processInfo = ref({ ...initialProcessInfo });
const hooks = ref<HookItem[]>(initialHooks.map((item) => ({ ...item })));
const resources = ref<ResourceItem[]>(initialResources.map((item) => ({ ...item })));
const logs = ref<LogEntry[]>([
  { time: nowStamp(), level: "info", message: "UI demo ready. Auto initialization will start." },
]);

const t = (key: string) => locales[locale.value][key] ?? key;
const isAttached = computed(() => connection.value === "attached");
const activeHookCount = computed(() => hooks.value.filter((hook) => hook.active).length);
const readyResourceCount = computed(() => resources.value.filter((item) => item.status === "ready").length);
const noticeKey = computed(() => (adapterMode.value === "bridge" ? "bridgeNotice" : "mockNotice"));
const instantResearchHook = computed(() => hooks.value.find((hook) => hook.id === "research_instant"));
const resourceInitHook = computed<HookItem>(() => {
  const activeCount = resourceHookIds.filter((hookId) => hooks.value.find((hook) => hook.id === hookId)?.active).length;
  return {
    id: "resource_init",
    labelKey: "resourceInit",
    descriptionKey: "resourceInitDesc",
    active: activeCount === resourceHookIds.length,
    rva: `${activeCount}/${resourceHookIds.length}`,
    risk: "low",
  };
});
const visibleHooks = computed(() => [resourceInitHook.value]);

function log(level: LogEntry["level"], message: string) {
  logs.value.unshift({ time: nowStamp(), level, message });
  logs.value = logs.value.slice(0, 80);
}

function syncBridgeStatus(status: BridgeStatus) {
  connection.value = status.pid ? "attached" : "detached";
  processInfo.value.pid = status.pid ?? initialProcessInfo.pid;
  processInfo.value.module = status.module ? status.module.split(/[\\/]/).pop() ?? processInfo.value.module : processInfo.value.module;
  processInfo.value.base = bridgeAddress(status.moduleBase);
  hooks.value.forEach((hook) => {
    hook.active = status.active.includes(hook.id);
    const resolved = status.resolved[hook.id];
    if (resolved) {
      hook.rva = bridgeAddress(resolved.rva);
    }
  });
}

function syncBridgeDefinition(definition: BridgeDefinition) {
  processInfo.value.name = definition.process.name;
  processInfo.value.module = definition.process.module;
  hooks.value = definition.hooks.map((hook) => ({
    id: hook.id,
    labelKey: hook.labelKey,
    descriptionKey: hook.descriptionKey,
    active: hooks.value.find((item) => item.id === hook.id)?.active ?? false,
    rva: bridgeAddress(hook.rva),
    risk: hook.risk,
  }));
  resources.value = definition.resources.map((resource) => ({
    id: resource.id,
    labelKey: resource.labelKey,
    value: resources.value.find((item) => item.id === resource.id)?.value ?? 9999,
    address: "0x00000000",
    status: "idle",
  }));
}

async function ensureBridgeRuntime() {
  try {
    const state = await invoke<string>("ensure_bridge");
    log("info", `Bridge runtime ${state}.`);
  } catch (error) {
    log("warn", `Bridge runtime command skipped: ${error instanceof Error ? error.message : error}`);
  }
}

async function scan() {
  connection.value = "scanning";
  log("info", "Checking local bridge on 127.0.0.1:8765...");
  try {
    const definition = await bridgeApi.definition();
    syncBridgeDefinition(definition.definition);
    const result = await bridgeApi.status();
    adapterMode.value = "bridge";
    syncBridgeStatus(result.status);
    log("ok", "Bridge is online. Real backend adapter selected.");
  } catch (error) {
    adapterMode.value = "mock";
    connection.value = "failed";
    log("warn", `Bridge unavailable, using mock adapter. ${error instanceof Error ? error.message : ""}`);
  }
}

async function setResourceCaptures(enabled: boolean) {
  for (const hookId of resourceHookIds) {
    const result = await bridgeApi.setHook(hookId, enabled);
    syncBridgeStatus(result.status);
  }
}

async function enableResourceCaptures() {
  await setResourceCaptures(true);
}

async function toggleVisibleHook(hook: HookItem) {
  if (hook.id === "resource_init") {
    if (!isAttached.value) {
      log("warn", "Attach before enabling hooks.");
      return;
    }
    try {
      await setResourceCaptures(!hook.active);
      log(!hook.active ? "ok" : "info", `resource captures ${!hook.active ? "enabled" : "disabled"} through bridge.`);
    } catch (error) {
      log("error", `resource captures toggle failed: ${error instanceof Error ? error.message : error}`);
    }
    return;
  }
  await toggleHook(hook);
}

async function autoInitialize() {
  connection.value = "scanning";
  log("info", "Auto-initializing bridge, process attach, and resource captures...");
  try {
    void ensureBridgeRuntime();
    const definition = await bridgeApi.definition();
    syncBridgeDefinition(definition.definition);
    const attachResult = await bridgeApi.attach();
    adapterMode.value = "bridge";
    syncBridgeStatus(attachResult.status);
    await enableResourceCaptures();
    setTestResult("bridge", "pass");
    setTestResult("attach", "pass");
    setTestResult("init", "pass");
    log("ok", "Auto initialization complete. Resource captures are active; instant research remains off.");
  } catch (error) {
    adapterMode.value = "mock";
    connection.value = "failed";
    log("error", `Auto initialization failed: ${error instanceof Error ? error.message : error}`);
  }
}

async function toggleAttach() {
  if (isAttached.value) {
    if (adapterMode.value === "bridge") {
      try {
        const result = await bridgeApi.detach();
        syncBridgeStatus(result.status);
        log("warn", "Detached bridge backend and disabled active hooks.");
        return;
      } catch (error) {
        log("error", `Bridge detach failed: ${error instanceof Error ? error.message : error}`);
      }
    }
    connection.value = "detached";
    hooks.value.forEach((hook) => {
      hook.active = false;
    });
    resources.value.forEach((item) => {
      item.status = "idle";
      item.address = "0x00000000";
    });
    log("warn", "Detached mock backend and disabled active hooks.");
    return;
  }
  connection.value = "scanning";
  try {
    const result = await bridgeApi.attach();
    adapterMode.value = "bridge";
    syncBridgeStatus(result.status);
    log("ok", `Attached bridge backend to PID ${result.status.pid}.`);
  } catch (error) {
    adapterMode.value = "bridge";
    connection.value = "failed";
    log("error", `Bridge attach failed: ${error instanceof Error ? error.message : error}`);
  }
}

async function toggleHook(hook: HookItem) {
  if (!isAttached.value) {
    log("warn", "Attach before enabling hooks.");
    return;
  }
  const next = !hook.active;
  if (adapterMode.value === "bridge") {
    try {
      const result = await bridgeApi.setHook(hook.id, next);
      syncBridgeStatus(result.status);
      log(next ? "ok" : "info", `${hook.id} ${next ? "enabled" : "disabled"} through bridge.`);
      return;
    } catch (error) {
      log("error", `${hook.id} bridge toggle failed: ${error instanceof Error ? error.message : error}`);
      return;
    }
  }
  hook.active = !hook.active;
  log(hook.active ? "ok" : "info", `${hook.id} ${hook.active ? "enabled" : "disabled"} at RVA ${hook.rva}.`);
}

async function readResource(item: ResourceItem, index: number) {
  if (!isAttached.value) {
    log("warn", "Attach before reading resources.");
    return;
  }
  if (adapterMode.value === "bridge") {
    try {
      const result = await bridgeApi.readResource(item.id);
      item.status = "ready";
      item.address = bridgeAddress(result.address);
      item.value = result.value;
      log("ok", `${item.id} read ${item.value} at ${item.address} through bridge.`);
      return;
    } catch (error) {
      item.status = "stale";
      log("error", `${item.id} bridge read failed: ${error instanceof Error ? error.message : error}`);
      return;
    }
  }
  item.status = "ready";
  item.address = `0x${(0x100244 + index * 0x814).toString(16).toUpperCase()}`;
  item.value = Math.max(0, item.value + Math.round(Math.random() * 120 - 40));
  log("ok", `${item.id} read ${item.value} at ${item.address}.`);
}

async function writeResource(item: ResourceItem) {
  if (!isAttached.value) {
    log("warn", "Attach before writing resources.");
    return;
  }
  if (adapterMode.value === "bridge") {
    try {
      const result = await bridgeApi.writeResource(item.id, item.value);
      item.status = "ready";
      item.address = bridgeAddress(result.address);
      item.value = result.value;
      log("ok", `${item.id} write ${item.value} to ${item.address} through bridge.`);
      return;
    } catch (error) {
      item.status = "stale";
      log("error", `${item.id} bridge write failed: ${error instanceof Error ? error.message : error}`);
      return;
    }
  }
  item.status = "ready";
  log("ok", `${item.id} write ${item.value} to ${item.address}.`);
}

async function toggleInstantResearch() {
  const hook = instantResearchHook.value;
  if (!hook) {
    log("error", "Instant research hook is unavailable.");
    return;
  }
  await toggleHook(hook);
}

function clearLogs() {
  logs.value = [];
}

function setTestResult(name: keyof typeof testResults.value, result: "pass" | "fail") {
  testResults.value[name] = result;
}

async function runBridgeTest() {
  try {
    await bridgeApi.health();
    const definition = await bridgeApi.definition();
    syncBridgeDefinition(definition.definition);
    adapterMode.value = "bridge";
    setTestResult("bridge", "pass");
    log("ok", "Functional test: bridge is online and definition loaded.");
  } catch (error) {
    adapterMode.value = "mock";
    setTestResult("bridge", "fail");
    log("error", `Functional test bridge check failed: ${error instanceof Error ? error.message : error}`);
  }
}

async function runAttachTest() {
  try {
    const result = await bridgeApi.attach();
    adapterMode.value = "bridge";
    syncBridgeStatus(result.status);
    setTestResult("attach", "pass");
    log("ok", `Functional test: attached PID ${result.status.pid}.`);
  } catch (error) {
    setTestResult("attach", "fail");
    log("error", `Functional test attach failed: ${error instanceof Error ? error.message : error}`);
  }
}

async function runInitHookTest() {
  try {
    await enableResourceCaptures();
    setTestResult("init", "pass");
    log("ok", "Functional test: all resource capture hooks enabled.");
  } catch (error) {
    setTestResult("init", "fail");
    log("error", `Functional test resource init failed: ${error instanceof Error ? error.message : error}`);
  }
}

async function runResourceReadTest() {
  const item = resources.value.find((resource) => resource.id === testResourceId.value);
  if (!item) {
    setTestResult("resourceRead", "fail");
    log("error", `Functional test resource not found: ${testResourceId.value}`);
    return;
  }
  try {
    const result = await bridgeApi.readResource(item.id);
    item.status = "ready";
    item.address = bridgeAddress(result.address);
    item.value = result.value;
    setTestResult("resourceRead", "pass");
    log("ok", `Functional test: read ${item.id}=${item.value} at ${item.address}.`);
  } catch (error) {
    item.status = "stale";
    setTestResult("resourceRead", "fail");
    log("error", `Functional test resource read failed: ${error instanceof Error ? error.message : error}`);
  }
}

async function runResourceWriteTest() {
  const item = resources.value.find((resource) => resource.id === testResourceId.value);
  if (!item) {
    setTestResult("resourceWrite", "fail");
    log("error", `Functional test resource not found: ${testResourceId.value}`);
    return;
  }
  try {
    const result = await bridgeApi.writeResource(item.id, testWriteValue.value);
    item.status = "ready";
    item.address = bridgeAddress(result.address);
    item.value = result.value;
    setTestResult("resourceWrite", "pass");
    log("ok", `Functional test: wrote ${item.id}=${item.value} to ${item.address}.`);
  } catch (error) {
    item.status = "stale";
    setTestResult("resourceWrite", "fail");
    log("error", `Functional test resource write failed: ${error instanceof Error ? error.message : error}`);
  }
}

async function runInstantResearchTest() {
  try {
    const result = await bridgeApi.setHook("research_instant", true);
    syncBridgeStatus(result.status);
    setTestResult("instantResearch", "pass");
    log("ok", "Functional test: instant research hook enabled.");
  } catch (error) {
    setTestResult("instantResearch", "fail");
    log("error", `Functional test instant research failed: ${error instanceof Error ? error.message : error}`);
  }
}

function testIcon(result: "pending" | "pass" | "fail") {
  if (result === "pass") {
    return CheckCircle2;
  }
  if (result === "fail") {
    return XCircle;
  }
  return Circle;
}

onMounted(() => {
  void autoInitialize();
});
</script>

<template>
  <main class="shell" :data-theme="theme">
    <aside class="sidebar" aria-label="Navigation">
      <div class="brand">
        <div class="brand-mark"><Zap :size="20" /></div>
        <div>
          <h1>{{ t("appTitle") }}</h1>
          <p>{{ t("appSubtitle") }}</p>
        </div>
      </div>

      <nav class="nav-list">
        <button :class="{ active: activeView === 'overview' }" @click="activeView = 'overview'">
          <Activity :size="18" />{{ t("overview") }}
        </button>
        <button :class="{ active: activeView === 'hooks' }" @click="activeView = 'hooks'">
          <PlugZap :size="18" />{{ t("hooks") }}
        </button>
        <button :class="{ active: activeView === 'resources' }" @click="activeView = 'resources'">
          <Cpu :size="18" />{{ t("resources") }}
        </button>
        <button :class="{ active: activeView === 'research' }" @click="activeView = 'research'">
          <Bolt :size="18" />{{ t("research") }}
        </button>
        <button :class="{ active: activeView === 'test' }" @click="activeView = 'test'">
          <FlaskConical :size="18" />{{ t("functionalTest") }}
        </button>
        <button :class="{ active: activeView === 'logs' }" @click="activeView = 'logs'">
          <ScrollText :size="18" />{{ t("logs") }}
        </button>
      </nav>

    </aside>

    <section class="workspace">
      <header class="toolbar">
        <div class="process-strip">
          <span class="status-inline"><i class="status-dot" :data-state="connection"></i>{{ t(connection) }}</span>
          <span><TerminalSquare :size="17" /> {{ t("process") }}: {{ processInfo.pid }}</span>
        </div>
        <div class="tool-actions">
          <button class="icon-button" :title="t('scan')" @click="scan"><Search :size="18" /></button>
          <button class="icon-button" :title="t('language')" @click="locale = locale === 'zh-CN' ? 'en-US' : 'zh-CN'">
            <Languages :size="18" />
          </button>
          <button class="icon-button" :title="t('theme')" @click="theme = theme === 'dark' ? 'light' : 'dark'">
            <Moon v-if="theme === 'dark'" :size="18" />
            <Sun v-else :size="18" />
          </button>
          <button class="primary-action" @click="toggleAttach">
            <Power :size="18" />{{ isAttached ? t("detach") : t("attach") }}
          </button>
        </div>
      </header>

      <div class="notice">
        <strong>{{ adapterMode.toUpperCase() }}</strong>
        <span>{{ t(noticeKey) }}</span>
      </div>

      <section v-if="activeView === 'overview'" class="overview-grid">
        <div class="metric-panel">
          <span>{{ t("hooks") }}</span>
          <strong>{{ activeHookCount }}/{{ hooks.length }}</strong>
          <small>{{ t("active") }}</small>
        </div>
        <div class="metric-panel accent-green">
          <span>{{ t("resources") }}</span>
          <strong>{{ readyResourceCount }}/{{ resources.length }}</strong>
          <small>{{ t("ready") }}</small>
        </div>
        <div class="metric-panel accent-amber">
          <span>{{ t("research") }}</span>
          <strong>{{ instantResearchHook?.active ? t("active") : t("inactive") }}</strong>
          <small>{{ t("instantResearch") }}</small>
        </div>
      </section>

      <section v-if="activeView === 'overview' || activeView === 'hooks'" class="section-block">
        <div class="section-title">
          <h2>{{ t("hooks") }}</h2>
          <span>{{ processInfo.base }}</span>
        </div>
        <div class="hook-list">
          <article v-for="hook in visibleHooks" :key="hook.id" class="hook-row">
            <button class="switch" :class="{ on: hook.active }" @click="toggleVisibleHook(hook)" :aria-label="t(hook.labelKey)">
              <span></span>
            </button>
            <div class="hook-copy">
              <strong>{{ t(hook.labelKey) }}</strong>
              <small>{{ t(hook.descriptionKey) }}</small>
            </div>
            <code>{{ hook.rva }}</code>
            <span class="pill" :class="hook.risk">{{ hook.risk }}</span>
          </article>
        </div>
      </section>

      <section v-if="activeView === 'overview' || activeView === 'resources'" class="section-block">
        <div class="section-title">
          <h2>{{ t("resources") }}</h2>
          <span>{{ t("targetValue") }}</span>
        </div>
        <div class="resource-table">
          <div class="table-head">
            <span>{{ t("resources") }}</span>
            <span>{{ t("currentValue") }}</span>
            <span>{{ t("address") }}</span>
            <span>{{ t("status") }}</span>
            <span></span>
          </div>
          <div v-for="(item, index) in resources" :key="item.id" class="resource-row">
            <strong>{{ t(item.labelKey) }}</strong>
            <input v-model.number="item.value" type="number" min="0" />
            <code>{{ item.address }}</code>
            <span class="state-chip" :data-state="item.status">{{ t(item.status) }}</span>
            <div class="row-actions">
              <button @click="readResource(item, index)">{{ t("read") }}</button>
              <button @click="writeResource(item)">{{ t("write") }}</button>
            </div>
          </div>
        </div>
      </section>

      <section v-if="activeView === 'overview' || activeView === 'research'" class="section-block research-panel">
        <div class="section-title">
          <h2>{{ t("research") }}</h2>
          <span>{{ t("instantResearch") }}</span>
        </div>
        <div v-if="instantResearchHook" class="research-controls">
          <button
            class="switch"
            :class="{ on: instantResearchHook.active }"
            @click="toggleInstantResearch"
            :aria-label="t('instantResearch')"
          >
            <span></span>
          </button>
          <div class="hook-copy">
            <strong>{{ t(instantResearchHook.labelKey) }}</strong>
            <small>{{ t(instantResearchHook.descriptionKey) }}</small>
          </div>
        </div>
      </section>

      <section v-if="activeView === 'test'" class="section-block functional-test">
        <div class="section-title">
          <h2>{{ t("functionalTest") }}</h2>
          <span>{{ adapterMode.toUpperCase() }}</span>
        </div>
        <div class="test-notice">{{ t("functionalTestNotice") }}</div>
        <div class="test-controls">
          <label>
            {{ t("testTarget") }}
            <select v-model="testResourceId">
              <option v-for="item in resources" :key="item.id" :value="item.id">{{ t(item.labelKey) }}</option>
            </select>
          </label>
          <label>
            {{ t("testValue") }}
            <input v-model.number="testWriteValue" type="number" min="0" />
          </label>
        </div>
        <div class="test-list">
          <article class="test-row" :data-result="testResults.bridge">
            <component :is="testIcon(testResults.bridge)" :size="18" />
            <strong>{{ t("testBridge") }}</strong>
            <span>{{ t(testResults.bridge) }}</span>
            <button @click="runBridgeTest">{{ t("runTest") }}</button>
          </article>
          <article class="test-row" :data-result="testResults.attach">
            <component :is="testIcon(testResults.attach)" :size="18" />
            <strong>{{ t("testAttach") }}</strong>
            <span>{{ t(testResults.attach) }}</span>
            <button @click="runAttachTest">{{ t("runTest") }}</button>
          </article>
          <article class="test-row" :data-result="testResults.init">
            <component :is="testIcon(testResults.init)" :size="18" />
            <strong>{{ t("testInitHook") }}</strong>
            <span>{{ t(testResults.init) }}</span>
            <button @click="runInitHookTest">{{ t("runTest") }}</button>
          </article>
          <article class="test-row" :data-result="testResults.resourceRead">
            <component :is="testIcon(testResults.resourceRead)" :size="18" />
            <strong>{{ t("testResourceRead") }}</strong>
            <span>{{ t(testResults.resourceRead) }}</span>
            <button @click="runResourceReadTest">{{ t("runTest") }}</button>
          </article>
          <article class="test-row" :data-result="testResults.resourceWrite">
            <component :is="testIcon(testResults.resourceWrite)" :size="18" />
            <strong>{{ t("testResourceWrite") }}</strong>
            <span>{{ t(testResults.resourceWrite) }}</span>
            <button @click="runResourceWriteTest">{{ t("runTest") }}</button>
          </article>
          <article class="test-row" :data-result="testResults.instantResearch">
            <component :is="testIcon(testResults.instantResearch)" :size="18" />
            <strong>{{ t("testInstantResearch") }}</strong>
            <span>{{ t(testResults.instantResearch) }}</span>
            <button @click="runInstantResearchTest">{{ t("runTest") }}</button>
          </article>
        </div>
      </section>

      <section v-if="activeView === 'overview' || activeView === 'logs'" class="section-block log-panel">
        <div class="section-title">
          <h2>{{ t("logs") }}</h2>
          <button class="ghost-action" @click="clearLogs"><RotateCcw :size="16" />{{ t("clearLogs") }}</button>
        </div>
        <div class="logs">
          <div v-for="entry in logs" :key="`${entry.time}-${entry.message}`" class="log-line" :data-level="entry.level">
            <span>{{ entry.time }}</span>
            <Circle :size="9" />
            <p>{{ entry.message }}</p>
          </div>
        </div>
      </section>
    </section>
  </main>
</template>
