// Firestore-backed remote command queue + MCP/OpenAPI endpoints so the Claude or
// ChatGPT app on a phone can talk to the car through Firebase with NO PC needed.
import { randomBytes } from "node:crypto";
import { getFirestore } from "firebase-admin/firestore";
import { HttpError, kv } from "./guard";

export type RemoteOp = "list_dir" | "read_file" | "write_file" | "exec";

export interface RemoteCommand {
  id: string;
  op: RemoteOp;
  path?: string;
  content?: string;
  encoding?: "utf-8" | "base64";
  max_bytes?: number;
  app?: string;
  args?: string;
  status: "pending" | "running" | "done" | "error";
  result?: string;
  createdAt: number;
  updatedAt: number;
}

const VALID_OPS = new Set<RemoteOp>(["list_dir", "read_file", "write_file", "exec"]);
const MCP_PROTOCOL_VERSION = "2025-03-26";

function cmdCollection(carId: string) {
  return getFirestore().collection(`cars/${carId}/commands`);
}

function makeId(): string {
  return randomBytes(10).toString("hex");
}

function sleep(ms: number) {
  return new Promise((r) => setTimeout(r, ms));
}

export async function enqueueCommand(
  carId: string,
  input: {
    op: string;
    path?: string;
    content?: string;
    encoding?: string;
    max_bytes?: number;
    app?: string;
    args?: string;
  },
  waitSeconds = 0
): Promise<RemoteCommand> {
  const op = input.op as RemoteOp;
  if (!VALID_OPS.has(op)) throw new HttpError(400, "bad_op");

  const now = Date.now();
  const id = makeId();
  const cmd: RemoteCommand = {
    id,
    op,
    status: "pending",
    createdAt: now,
    updatedAt: now,
  };
  if (input.path !== undefined) cmd.path = String(input.path);
  if (input.content !== undefined) cmd.content = String(input.content);
  if (input.encoding === "base64" || input.encoding === "utf-8") cmd.encoding = input.encoding;
  else if (op === "write_file") cmd.encoding = "utf-8";
  if (input.max_bytes !== undefined) cmd.max_bytes = Math.max(1, Math.min(1024 * 1024, Number(input.max_bytes) || 65536));
  if (input.app !== undefined) cmd.app = String(input.app);
  if (input.args !== undefined) cmd.args = String(input.args);

  const ref = cmdCollection(carId).doc(id);
  await ref.set(cmd);

  const maxWaitMs = Math.max(0, Math.min(45_000, waitSeconds * 1000));
  if (maxWaitMs > 0) {
    const deadline = Date.now() + maxWaitMs;
    while (Date.now() < deadline) {
      await sleep(1000);
      const snap = await ref.get();
      if (!snap.exists) break;
      const cur = snap.data() as RemoteCommand;
      if (cur.status === "done" || cur.status === "error") return cur;
    }
    const latest = await ref.get();
    return (latest.exists ? latest.data() : cmd) as RemoteCommand;
  }

  return cmd;
}

export async function getCommand(carId: string, id: string): Promise<RemoteCommand> {
  if (!/^[0-9a-f]{16,32}$/.test(id)) throw new HttpError(400, "bad_id");
  const snap = await cmdCollection(carId).doc(id).get();
  if (!snap.exists) throw new HttpError(404, "missing");
  return snap.data() as RemoteCommand;
}

export async function listCommands(carId: string, limit = 20): Promise<RemoteCommand[]> {
  const n = Math.max(1, Math.min(50, limit | 0));
  const snap = await cmdCollection(carId).orderBy("createdAt", "desc").limit(n).get();
  return snap.docs.map((d) => d.data() as RemoteCommand);
}

// ---- Car polling endpoints (plain kv format, no JSON parser needed on WinCE) ----

export async function claimNextCommand(carId: string): Promise<string> {
  const db = getFirestore();
  const col = cmdCollection(carId);
  const claimed = await db.runTransaction(async (tx) => {
    const q = col.where("status", "==", "pending").orderBy("createdAt", "asc").limit(1);
    const snap = await tx.get(q);
    if (snap.empty) return null;
    const doc = snap.docs[0];
    const data = doc.data() as RemoteCommand;
    tx.update(doc.ref, { status: "running", updatedAt: Date.now() });
    return data;
  });

  if (!claimed) return kv({ none: 1 });

  const out: Record<string, string | number> = {
    id: claimed.id,
    op: claimed.op,
  };
  if (claimed.path !== undefined) out.path = claimed.path;
  if (claimed.app !== undefined) out.app = claimed.app;
  if (claimed.args !== undefined) out.args = claimed.args;
  if (claimed.max_bytes !== undefined) out.max_bytes = claimed.max_bytes;
  if (claimed.encoding !== undefined) out.encoding = claimed.encoding;
  if (claimed.content !== undefined) {
    out.content_b64 =
      claimed.encoding === "base64"
        ? claimed.content
        : Buffer.from(claimed.content, "utf-8").toString("base64");
  }
  return kv(out);
}

export async function submitCommandResult(
  carId: string,
  id: string,
  status: string,
  body: Buffer
): Promise<string> {
  if (!/^[0-9a-f]{16,32}$/.test(id)) throw new HttpError(400, "bad_id");
  const finalStatus = status === "error" ? "error" : "done";
  const ref = cmdCollection(carId).doc(id);
  const snap = await ref.get();
  if (!snap.exists) throw new HttpError(404, "missing");
  await ref.update({
    status: finalStatus,
    result: body.toString("utf-8").slice(0, 512 * 1024),
    updatedAt: Date.now(),
  });
  return kv({ ok: 1 });
}

// ---- MCP & OpenAPI definitions ----

export const MCP_TOOLS = [
  {
    name: "list_dir",
    description: "List files, folders, and mounted drives on the Windows CE headunit (queued via Firebase, no PC required).",
    inputSchema: {
      type: "object",
      properties: {
        path: { type: "string", default: "\\", description: "Windows CE path (e.g. '\\' or '\\DiskA3')." },
        wait_s: { type: "integer", default: 25, description: "Seconds to wait for the car to reply." },
      },
      additionalProperties: false,
    },
  },
  {
    name: "read_file",
    description: "Read a file from the Windows CE headunit via Firebase.",
    inputSchema: {
      type: "object",
      properties: {
        path: { type: "string" },
        max_bytes: { type: "integer", default: 65536 },
        wait_s: { type: "integer", default: 25 },
      },
      required: ["path"],
      additionalProperties: false,
    },
  },
  {
    name: "write_file",
    description: "Write/overwrite a file on the Windows CE headunit via Firebase (e.g. '\\DiskA3\\hello.bat').",
    inputSchema: {
      type: "object",
      properties: {
        path: { type: "string" },
        content: { type: "string" },
        encoding: { type: "string", enum: ["utf-8", "base64"], default: "utf-8" },
        wait_s: { type: "integer", default: 25 },
      },
      required: ["path", "content"],
      additionalProperties: false,
    },
  },
  {
    name: "exec",
    description: "Launch an executable or batch file on Windows CE via CreateProcessW.",
    inputSchema: {
      type: "object",
      properties: {
        app: { type: "string", description: "e.g. '\\Windows\\cmd.exe'" },
        args: { type: "string", default: "", description: "e.g. '/c \\DiskA3\\hello.bat'" },
        wait_s: { type: "integer", default: 25 },
      },
      required: ["app"],
      additionalProperties: false,
    },
  },
  {
    name: "get_command",
    description: "Check the status/result of a previously queued car command.",
    inputSchema: {
      type: "object",
      properties: { id: { type: "string" } },
      required: ["id"],
      additionalProperties: false,
    },
  },
  {
    name: "list_commands",
    description: "List recent commands sent to the car and their statuses.",
    inputSchema: {
      type: "object",
      properties: { limit: { type: "integer", default: 20 } },
      additionalProperties: false,
    },
  },
];

export async function handleMcpRequest(carId: string, req: any): Promise<{ status: number; body?: any }> {
  const method = req?.method;
  const reqId = req?.id;
  const params = req?.params || {};

  if (reqId === undefined || reqId === null) return { status: 202 };

  if (method === "initialize") {
    return {
      status: 200,
      body: {
        jsonrpc: "2.0",
        id: reqId,
        result: {
          protocolVersion: params.protocolVersion || MCP_PROTOCOL_VERSION,
          capabilities: { tools: {} },
          serverInfo: { name: "azera-car-cloud", version: "1.0.0" },
        },
      },
    };
  }
  if (method === "ping") return { status: 200, body: { jsonrpc: "2.0", id: reqId, result: {} } };
  if (method === "tools/list") return { status: 200, body: { jsonrpc: "2.0", id: reqId, result: { tools: MCP_TOOLS } } };

  if (method === "tools/call") {
    const name = String(params.name || "");
    const args = params.arguments || {};
    try {
      let data: any;
      if (name === "get_command") data = await getCommand(carId, String(args.id || ""));
      else if (name === "list_commands") data = await listCommands(carId, Number(args.limit || 20));
      else if (VALID_OPS.has(name as RemoteOp)) {
        const waitS = args.wait_s === undefined ? 25 : Number(args.wait_s);
        data = await enqueueCommand(carId, { op: name, ...args }, waitS);
      } else {
        throw new HttpError(400, `unknown_tool_${name}`);
      }
      return {
        status: 200,
        body: {
          jsonrpc: "2.0",
          id: reqId,
          result: { content: [{ type: "text", text: JSON.stringify(data, null, 2) }] },
        },
      };
    } catch (e: any) {
      return {
        status: 200,
        body: {
          jsonrpc: "2.0",
          id: reqId,
          result: { content: [{ type: "text", text: `Error: ${e?.message || e}` }], isError: true },
        },
      };
    }
  }

  return {
    status: 200,
    body: { jsonrpc: "2.0", id: reqId, error: { code: -32601, message: `Method not found: ${method}` } },
  };
}

export function buildOpenApi(serverUrl: string) {
  return {
    openapi: "3.1.0",
    info: {
      title: "Azera Car Cloud Remote",
      version: "1.0.0",
      description: "Send commands to the Azera Windows CE headunit via Firebase (no PC needed).",
    },
    servers: [{ url: serverUrl }],
    paths: {
      "/remote/command": {
        post: {
          operationId: "sendCommand",
          summary: "Queue a command for the car and optionally wait for the result",
          requestBody: {
            required: true,
            content: {
              "application/json": {
                schema: {
                  type: "object",
                  required: ["op"],
                  properties: {
                    op: { type: "string", enum: ["list_dir", "read_file", "write_file", "exec"] },
                    path: { type: "string" },
                    content: { type: "string" },
                    encoding: { type: "string", enum: ["utf-8", "base64"] },
                    max_bytes: { type: "integer" },
                    app: { type: "string" },
                    args: { type: "string" },
                    wait_s: { type: "integer", default: 25 },
                  },
                },
              },
            },
          },
          responses: { "200": { description: "Command record with status and result" } },
        },
        get: {
          operationId: "getCommand",
          summary: "Check status/result of a queued command",
          parameters: [{ name: "id", in: "query", required: true, schema: { type: "string" } }],
          responses: { "200": { description: "Command record" } },
        },
      },
      "/remote/commands": {
        get: {
          operationId: "listCommands",
          summary: "List recent commands for the car",
          parameters: [{ name: "limit", in: "query", required: false, schema: { type: "integer", default: 20 } }],
          responses: { "200": { description: "Recent commands" } },
        },
      },
    },
  };
}
