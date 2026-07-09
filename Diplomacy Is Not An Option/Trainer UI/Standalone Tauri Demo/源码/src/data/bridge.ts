import { formatAddress } from "./trainer";

const BRIDGE_URL = "http://127.0.0.1:8765";

interface BridgeResponse<T> {
  ok: boolean;
  error?: string;
  status?: BridgeStatus;
  address?: number;
  value?: T;
}

export interface BridgeStatus {
  pid: number | null;
  module: string | null;
  moduleBase: number | null;
  active: string[];
  resolved: Record<string, { rva: number; matchCount: number; ambiguous: boolean; selectionMethod: string }>;
}

export interface BridgeDefinition {
  process: {
    name: string;
    module: string;
  };
  hooks: Array<{
    id: string;
    labelKey: string;
    descriptionKey: string;
    rva: number;
    risk: "low" | "medium";
  }>;
  resources: Array<{
    id: string;
    labelKey: string;
    featureName: string;
    slots: string[];
    dynamicOffset: number;
    constantOffset: number;
  }>;
}

async function request<T>(path: string, body?: unknown): Promise<T> {
  const response = await fetch(`${BRIDGE_URL}${path}`, {
    method: body === undefined ? "GET" : "POST",
    headers: body === undefined ? undefined : { "Content-Type": "application/json" },
    body: body === undefined ? undefined : JSON.stringify(body),
  });
  const payload = (await response.json()) as BridgeResponse<T>;
  if (!response.ok || !payload.ok) {
    throw new Error(payload.error ?? `Bridge request failed: ${path}`);
  }
  return payload as T;
}

export const bridgeApi = {
  async health() {
    return request<{ ok: true; runtime: string }>("/health");
  },
  async definition() {
    return request<{ ok: true; definition: BridgeDefinition }>("/definition");
  },
  async status() {
    return request<{ ok: true; status: BridgeStatus }>("/status");
  },
  async attach() {
    return request<{ ok: true; status: BridgeStatus }>("/attach", {});
  },
  async detach() {
    return request<{ ok: true; status: BridgeStatus }>("/detach", {});
  },
  async setHook(name: string, enabled: boolean) {
    return request<{ ok: true; status: BridgeStatus }>("/hook", { name, enabled });
  },
  async readResource(name: string) {
    return request<{ ok: true; name: string; address: number; value: number }>("/resource/read", { name });
  },
  async writeResource(name: string, value: number) {
    return request<{ ok: true; name: string; address: number; value: number }>("/resource/write", { name, value });
  },
};

export function bridgeAddress(value: number | null | undefined) {
  return formatAddress(value);
}
