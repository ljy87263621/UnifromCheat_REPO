export type Locale = "zh-CN" | "en-US";
export type ThemeMode = "dark" | "light";
export type ConnectionState = "detached" | "scanning" | "attached" | "failed";
export type AdapterMode = "bridge" | "mock";

export interface ResourceItem {
  id: string;
  labelKey: string;
  value: number;
  address: string;
  status: "idle" | "ready" | "stale";
}

export interface HookItem {
  id: string;
  labelKey: string;
  descriptionKey: string;
  active: boolean;
  rva: string;
  risk: "low" | "medium";
}

export interface LogEntry {
  time: string;
  level: "info" | "ok" | "warn" | "error";
  message: string;
}

export const locales: Record<Locale, Record<string, string>> = {
  "zh-CN": {
    appTitle: "Diplomacy 修改器",
    appSubtitle: "Standalone Tauri UI Demo",
    process: "进程",
    module: "模块",
    attached: "已附加",
    detached: "未附加",
    scanning: "扫描中",
    failed: "失败",
    attach: "附加",
    detach: "断开",
    scan: "扫描",
    theme: "主题",
    language: "语言",
    hooks: "功能",
    resources: "资源",
    research: "研究",
    logs: "日志",
    functionalTest: "功能测试",
    overview: "总览",
    resourceInit: "初始化资源",
    resourceInitDesc: "启用资源捕获并准备食物、木材、石材、铁、水晶、金币修改。",
    init: "初始化资源路径",
    initDesc: "安装捕获 Hook，用于解析资源动态地址。",
    resourceCaptureDesc: "安装该资源的独立捕获 Hook，用于读取真实动态地址。",
    researchInstant: "瞬间研究",
    researchInstantDesc: "将研究进度写入为完成状态。",
    active: "启用中",
    inactive: "未启用",
    read: "读取",
    write: "写入",
    apply: "应用",
    currentValue: "当前值",
    targetValue: "目标值",
    address: "地址",
    status: "状态",
    ready: "就绪",
    stale: "待刷新",
    idle: "空闲",
    food: "食物",
    wood: "木材",
    stone: "石材",
    iron: "铁",
    crystal: "水晶",
    coin: "金币",
    instantResearch: "瞬间研究",
    clearLogs: "清空日志",
    mockNotice: "当前是 UI Demo：按钮会更新模拟状态，不执行真实内存读写。",
    bridgeNotice: "当前连接 Python bridge：操作会调用现有 Standalone 后端。",
    testBridge: "Bridge 检查",
    testAttach: "附加进程",
    testInitHook: "初始化资源捕获",
    testResourceRead: "读取资源",
    testResourceWrite: "写入资源",
    testInstantResearch: "启用瞬间研究",
    runTest: "运行测试",
    testTarget: "测试目标",
    testValue: "测试值",
    pending: "待测试",
    pass: "通过",
    fail: "失败",
    functionalTestNotice: "请先启动游戏并进入存档。写入测试会调用真实后端，请只在可回退的测试存档中操作。",
  },
  "en-US": {
    appTitle: "Diplomacy Trainer",
    appSubtitle: "Standalone Tauri UI Demo",
    process: "Process",
    module: "Module",
    attached: "Attached",
    detached: "Detached",
    scanning: "Scanning",
    failed: "Failed",
    attach: "Attach",
    detach: "Detach",
    scan: "Scan",
    theme: "Theme",
    language: "Language",
    hooks: "Hooks",
    resources: "Resources",
    research: "Research",
    logs: "Logs",
    functionalTest: "Functional test",
    overview: "Overview",
    resourceInit: "Init resources",
    resourceInitDesc: "Enable resource captures and prepare food, wood, stone, iron, crystal, and coin edits.",
    init: "Init resource paths",
    initDesc: "Installs the capture hook used to resolve dynamic resource addresses.",
    resourceCaptureDesc: "Installs this resource capture hook to read the real dynamic address.",
    researchInstant: "Instant research",
    researchInstantDesc: "Writes research progress as completed.",
    active: "Active",
    inactive: "Inactive",
    read: "Read",
    write: "Write",
    apply: "Apply",
    currentValue: "Current",
    targetValue: "Target",
    address: "Address",
    status: "Status",
    ready: "Ready",
    stale: "Refresh",
    idle: "Idle",
    food: "Food",
    wood: "Wood",
    stone: "Stone",
    iron: "Iron",
    crystal: "Crystal",
    coin: "Coin",
    instantResearch: "Instant research",
    clearLogs: "Clear logs",
    mockNotice: "This is a UI demo: actions update mock state and do not touch process memory.",
    bridgeNotice: "Python bridge is connected: actions call the existing Standalone backend.",
    testBridge: "Bridge check",
    testAttach: "Attach process",
    testInitHook: "Init resource captures",
    testResourceRead: "Read resource",
    testResourceWrite: "Write resource",
    testInstantResearch: "Enable instant research",
    runTest: "Run test",
    testTarget: "Test target",
    testValue: "Test value",
    pending: "Pending",
    pass: "Pass",
    fail: "Fail",
    functionalTestNotice: "Start the game and load a save first. Write tests call the real backend; use a disposable test save.",
  },
};

export const processInfo = {
  name: "Diplomacy is Not an Option.exe",
  pid: 18848,
  module: "lib_burst_generated.dll",
  base: "0x7FF8A3200000",
};

export const hooks: HookItem[] = [
  {
    id: "init",
    labelKey: "init",
    descriptionKey: "initDesc",
    active: false,
    rva: "0x26B149",
    risk: "low",
  },
  {
    id: "wood",
    labelKey: "wood",
    descriptionKey: "resourceCaptureDesc",
    active: false,
    rva: "0x1BE8C6",
    risk: "low",
  },
  {
    id: "stone",
    labelKey: "stone",
    descriptionKey: "resourceCaptureDesc",
    active: false,
    rva: "0x1BE9A3",
    risk: "low",
  },
  {
    id: "iron",
    labelKey: "iron",
    descriptionKey: "resourceCaptureDesc",
    active: false,
    rva: "0x26B069",
    risk: "low",
  },
  {
    id: "research_instant",
    labelKey: "researchInstant",
    descriptionKey: "researchInstantDesc",
    active: false,
    rva: "0x6D9D1F",
    risk: "medium",
  },
];

export const resources: ResourceItem[] = [
  { id: "food", labelKey: "food", value: 9999, address: "0x00000000", status: "idle" },
  { id: "wood", labelKey: "wood", value: 9999, address: "0x00000000", status: "idle" },
  { id: "stone", labelKey: "stone", value: 9999, address: "0x00000000", status: "idle" },
  { id: "iron", labelKey: "iron", value: 9999, address: "0x00000000", status: "idle" },
  { id: "crystal", labelKey: "crystal", value: 9999, address: "0x00000000", status: "idle" },
  { id: "coin", labelKey: "coin", value: 9999, address: "0x00000000", status: "idle" },
];

export function nowStamp() {
  return new Intl.DateTimeFormat("zh-CN", {
    hour: "2-digit",
    minute: "2-digit",
    second: "2-digit",
    hour12: false,
  }).format(new Date());
}

export function formatAddress(value: number | null | undefined) {
  if (!value) {
    return "0x00000000";
  }
  return `0x${value.toString(16).toUpperCase()}`;
}
