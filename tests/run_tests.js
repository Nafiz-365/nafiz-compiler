#!/usr/bin/env node
'use strict';

const fs = require('fs');
const path = require('path');
const { execFileSync } = require('child_process');

const TESTS_DIR = __dirname;
const PROJECT_DIR = path.resolve(TESTS_DIR, '..');
const CATEGORIES = [
  'valid',
  'lexical_errors',
  'syntax_errors',
  'semantic_errors',
  'runtime_errors',
];

function defaultBinary() {
  const name = process.platform === 'win32' ? 'compiler.exe' : 'compiler';
  return path.join(PROJECT_DIR, name);
}

function normalize(text) {
  return String(text).replace(/\r\n/g, '\n');
}

function runCompiler(binary, args) {
  try {
    const stdout = execFileSync(binary, args, {
      encoding: 'utf8',
      stdio: ['ignore', 'pipe', 'pipe'],
      timeout: 5000,
    });
    return { code: 0, stdout, stderr: '' };
  } catch (err) {
    return {
      code: typeof err.status === 'number' ? err.status : 1,
      stdout: err.stdout ? String(err.stdout) : '',
      stderr: err.stderr ? String(err.stderr) : '',
    };
  }
}

function checkHumanOutput(binary, failures) {
  let passed = 0;
  let failed = 0;

  for (const category of CATEGORIES) {
    const catDir = path.join(TESTS_DIR, category);
    if (!fs.existsSync(catDir)) continue;
    const sources = fs.readdirSync(catDir).filter((f) => f.endsWith('.nkt')).sort();
    if (sources.length === 0) continue;

    console.log(`--- ${category} ---`);
    for (const file of sources) {
      const srcPath = path.join(catDir, file);
      const expPath = srcPath.replace(/\.nkt$/, '.expected');
      if (!fs.existsSync(expPath)) {
        failed++;
        failures.push(`${category}/${file}: missing .expected`);
        console.log(`  FAIL ${file} (missing .expected)`);
        continue;
      }
      const res = runCompiler(binary, [srcPath]);
      const got = normalize(res.stdout + res.stderr);
      const want = normalize(fs.readFileSync(expPath, 'utf8'));
      const wantRc = category === 'valid' ? 0 : 1;

      if (res.code === wantRc && got === want) {
        passed++;
        console.log(`  PASS ${file}`);
      } else {
        failed++;
        failures.push(`${category}/${file}`);
        console.log(`  FAIL ${file}`);
        if (res.code !== wantRc)
          console.log(`       exit code ${res.code}, expected ${wantRc}`);
        if (got !== want) {
          console.log(`       expected: ${JSON.stringify(want)}`);
          console.log(`       actual:   ${JSON.stringify(got)}`);
        }
      }
    }
  }
  return { passed, failed };
}

function checkJsonOutput(binary, failures) {
  let passed = 0;
  let failed = 0;

  console.log('--- json output ---');
  for (const category of CATEGORIES) {
    const catDir = path.join(TESTS_DIR, category);
    if (!fs.existsSync(catDir)) continue;
    const sources = fs.readdirSync(catDir).filter((f) => f.endsWith('.nkt')).sort();

    for (const file of sources) {
      const srcPath = path.join(catDir, file);
      const label = `${category}/${file}`;
      const res = runCompiler(binary, ['--json', srcPath]);
      const problems = [];

      let data = null;
      try {
        data = JSON.parse(res.stdout);
      } catch (err) {
        problems.push(`invalid JSON: ${err.message}`);
      }

      if (data !== null) {
        const wantOk = category === 'valid';
        if (data.success !== wantOk) {
          problems.push(`success=${data.success}, expected ${wantOk}`);
        }
        for (const key of ['errors', 'symbol_table', 'tac']) {
          if (!Array.isArray(data[key])) problems.push(`'${key}' is not an array`);
        }
        if (typeof data.ast !== 'string') problems.push("'ast' is not a string");
        if (typeof data.output !== 'string') problems.push("'output' is not a string");

        if (!wantOk) {
          if (!Array.isArray(data.errors) || data.errors.length === 0)
            problems.push('no errors reported');
          if (category !== 'runtime_errors' && Array.isArray(data.tac) && data.tac.length > 0)
            problems.push('bytecode emitted despite compile error');
          for (const err of data.errors || []) {
            if (!['lexical', 'syntax', 'semantic', 'runtime'].includes(err.phase))
              problems.push(`unexpected phase: ${err.phase}`);
          }
        } else {
          if (!data.tac || data.tac.length === 0) problems.push('no bytecode emitted');
          if (!data.ast) problems.push('no AST emitted');
          if (!data.output) problems.push('no runtime output');
        }
      }

      if (problems.length > 0) {
        failed++;
        failures.push(`json ${label}`);
        console.log(`  FAIL ${label}`);
        for (const p of problems) console.log(`       ${p}`);
      } else {
        passed++;
        console.log(`  PASS ${label}`);
      }
    }
  }
  return { passed, failed };
}

function main() {
  const binary = process.argv[2] || defaultBinary();
  if (!fs.existsSync(binary)) {
    console.error(`error: compiler binary not found: ${binary}`);
    process.exit(2);
  }
  const failures = [];
  const h = checkHumanOutput(binary, failures);
  console.log('');
  const j = checkJsonOutput(binary, failures);
  const passed = h.passed + j.passed;
  const failed = h.failed + j.failed;
  console.log('');
  console.log(`total: ${passed + failed}, passed: ${passed}, failed: ${failed}`);
  if (failures.length > 0) process.exit(1);
}

main();
