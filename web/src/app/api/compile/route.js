import { NextResponse } from "next/server";
import { execFile } from "child_process";
import fs from "fs/promises";
import os from "os";
import path from "path";
import crypto from "crypto";
import { compileAndRunNafiz365 } from "@/lib/nafizEngine";

export const runtime = "nodejs";

function errorPayload(message, status = 500) {
  return NextResponse.json(
    {
      success: false,
      errors: [{ phase: "server", line: 0, message }],
      ast: "",
      symbol_table: [],
      tac: [],
      output: "",
    },
    { status }
  );
}

function resolveCompilerBinary() {
  const binName = process.platform === "win32" ? "compiler.exe" : "compiler";
  return path.resolve(process.cwd(), "..", binName);
}

function runCompilerJson(binaryPath, sourcePath) {
  return new Promise((resolve, reject) => {
    execFile(
      binaryPath,
      ["--json", sourcePath],
      { timeout: 5000, maxBuffer: 2 * 1024 * 1024 },
      (error, stdout, stderr) => {
        if (error && (error.killed || error.signal === "SIGTERM")) {
          reject(new Error("Compiler timed out after 5 seconds."));
          return;
        }
        if (stdout && stdout.trim().length > 0) {
          resolve({ stdout, stderr });
          return;
        }
        reject(
          new Error(
            stderr?.trim() || error?.message || "Compiler produced no output."
          )
        );
      }
    );
  });
}

export async function POST(request) {
  let body;
  try {
    body = await request.json();
  } catch {
    return errorPayload("Invalid JSON request body.", 400);
  }

  if (!body || typeof body.code !== "string") {
    return errorPayload("Request body must include a string 'code' field.", 400);
  }

  // 1. Optional remote compiler backend if configured
  const remoteBase = process.env.COMPILER_API_URL?.trim().replace(/\/+$/, "");
  if (remoteBase) {
    try {
      const controller = new AbortController();
      const timer = setTimeout(() => controller.abort(), 5000);
      const resp = await fetch(`${remoteBase}/api/compile`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ code: body.code }),
        signal: controller.signal,
      });
      clearTimeout(timer);
      const data = await resp.json();
      return NextResponse.json(data, { status: resp.status });
    } catch (err) {
      return errorPayload(
        err instanceof Error
          ? `Remote compiler error: ${err.message}`
          : "Remote compiler request failed.",
        502
      );
    }
  }

  // 2. Native C compiler binary when available (local dev / Railway)
  const compilerBin = resolveCompilerBinary();
  let hasNativeBinary = false;
  try {
    await fs.access(compilerBin);
    hasNativeBinary = true;
  } catch {
    hasNativeBinary = false;
  }

  if (!hasNativeBinary) {
    // 3. Serverless JS fallback for Vercel deployments (zero .env, zero external backend)
    const result = compileAndRunNafiz365(body.code);
    return NextResponse.json(result, { status: 200 });
  }

  const tmpFile = path.join(
    os.tmpdir(),
    `nkt-${Date.now()}-${crypto.randomBytes(6).toString("hex")}.nkt`
  );

  try {
    await fs.writeFile(tmpFile, body.code, "utf8");
    const { stdout } = await runCompilerJson(compilerBin, tmpFile);
    const result = JSON.parse(stdout);
    return NextResponse.json(result, { status: 200 });
  } catch (err) {
    return errorPayload(
      err instanceof Error ? err.message : "Compilation failed.",
      500
    );
  } finally {
    await fs.unlink(tmpFile).catch(() => {});
  }
}
