export interface BridgeRequest {
  method: string;
  params?: unknown;
}

export interface BridgeResponse<T = unknown> {
  ok: boolean;
  result?: T;
  error?: string;
}

export interface EditorBridge {
  invoke<T = unknown>(method: string, params?: unknown): Promise<T>;
  readonly kind: "tauri" | "http" | "memory";
}

type Handler = (params: unknown) => unknown | Promise<unknown>;

declare global {
  interface Window {
    __TAURI__?: { invoke?: (command: string, args?: Record<string, unknown>) => Promise<unknown> };
    __B2D_BRIDGE__?: (request: BridgeRequest) => Promise<BridgeResponse>;
  }
}

export class MemoryBridge implements EditorBridge {
  readonly kind = "memory" as const;
  private handlers = new Map<string, Handler>();

  handle(method: string, handler: Handler): void {
    this.handlers.set(method, handler);
  }

  async invoke<T = unknown>(method: string, params?: unknown): Promise<T> {
    const handler = this.handlers.get(method);
    if (!handler) throw new Error(`no handler for ${method}`);
    return (await handler(params)) as T;
  }
}

export class TauriBridge implements EditorBridge {
  readonly kind = "tauri" as const;

  async invoke<T = unknown>(method: string, params?: unknown): Promise<T> {
    const invoke = window.__TAURI__?.invoke;
    if (!invoke) throw new Error("tauri runtime unavailable");
    return (await invoke("b2d_invoke", { method, params: params ?? null })) as T;
  }
}

export class HttpBridge implements EditorBridge {
  readonly kind = "http" as const;

  constructor(private readonly endpoint: string) {}

  async invoke<T = unknown>(method: string, params?: unknown): Promise<T> {
    const response = await fetch(this.endpoint, {
      method: "POST",
      headers: { "content-type": "application/json" },
      body: JSON.stringify({ method, params: params ?? null })
    });
    if (!response.ok) throw new Error(`bridge failed: ${response.status}`);
    const payload = (await response.json()) as BridgeResponse<T>;
    if (!payload.ok) throw new Error(payload.error ?? "bridge error");
    return payload.result as T;
  }
}

export function createBridge(): EditorBridge {
  if (typeof window !== "undefined" && window.__TAURI__?.invoke) return new TauriBridge();
  if (typeof window !== "undefined" && window.__B2D_BRIDGE__) {
    const custom = window.__B2D_BRIDGE__;
    return {
      kind: "http",
      invoke: async <T>(method: string, params?: unknown): Promise<T> => {
        const response = await custom({ method, params });
        if (!response.ok) throw new Error(response.error ?? "bridge error");
        return response.result as T;
      }
    };
  }
  return new MemoryBridge();
}
