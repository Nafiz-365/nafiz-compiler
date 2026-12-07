import { NextResponse } from "next/server";
import { execFile } from "child_process";
import fs from "fs/promises";
import os from "os";
import path from "path";
import crypto from "crypto";

export const runtime = "nodejs";

function resolveCompilerBinary() {
  const binName = process.platform === "win32" ? "compiler.exe" : "compiler";
  // When Next.js runs in `web/`, the compiler binary lives in `../compiler(.exe)`.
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
        // Exit code 1 is expected when compilation reports lexical/syntax/semantic errors;
        // stdout still holds the structured JSON document.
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
    return NextResponse.json(
      {
        success: false,
        errors: [
          { phase: "server", line: 0, message: "Invalid JSON request body." },
        ],
        ast: "",
        symbol_table: [],
        tac: [],
      },
      { status: 400 }
    );
  }

  if (!body || typeof body.code !== "string") {
    return NextResponse.json(
      {
        success: false,
        errors: [
          {
            phase: "server",
            line: 0,
            message: "Request body must include a string 'code' field.",
          },
        ],
        ast: "",
        symbol_table: [],
        tac: [],
      },
      { status: 400 }
    );
  }

  const compilerBin = resolveCompilerBinary();
  try {
    await fs.access(compilerBin);
  } catch {
    return NextResponse.json(
      {
        success: false,
        errors: [
          {
            phase: "server",
            line: 0,
            message: `Compiler binary not found at ${compilerBin}. Run 'make' first.`,
          },
        ],
        ast: "",
        symbol_table: [],
        tac: [],
      },
      { status: 500 }
    );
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
    return NextResponse.json(
      {
        success: false,
        errors: [
          {
            phase: "server",
            line: 0,
            message: err instanceof Error ? err.message : "Compilation failed.",
          },
        ],
        ast: "",
        symbol_table: [],
        tac: [],
      },
      { status: 500 }
    );
  } finally {
    await fs.unlink(tmpFile).catch(() => {});
  }
}
