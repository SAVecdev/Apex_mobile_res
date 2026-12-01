#!/usr/bin/env bash
# Puente Claude Code -> OpenAI Codex CLI.
# Uso: bash .claude/run-codex.sh "<instrucciones>"
# Exit 0 = Codex terminó (imprime últimas 25 líneas del log)
# Exit 2 = FALLBACK_TO_CLAUDE (Codex no disponible o falló)

set -u
cd "$(dirname "$0")/.." || exit 2

LOG=".claude/codex_last.log"
PROMPT="${1:-}"

if [ -z "$PROMPT" ]; then
  echo "Uso: bash .claude/run-codex.sh \"<prompt>\""
  echo "FALLBACK_TO_CLAUDE"
  exit 2
fi

# 1) Resolver binario de Codex: PATH -> $CODEX_BIN -> app de Microsoft Store
CODEX=""
if command -v codex >/dev/null 2>&1; then
  CODEX="codex"
elif [ -n "${CODEX_BIN:-}" ] && [ -x "$CODEX_BIN" ]; then
  CODEX="$CODEX_BIN"
elif command -v powershell.exe >/dev/null 2>&1; then
  LOC=$(powershell.exe -NoProfile -Command "(Get-AppxPackage -Name OpenAI.Codex).InstallLocation" 2>/dev/null | tr -d '\r')
  if [ -n "$LOC" ]; then
    CAND=$(cygpath -u "$LOC\\app\\resources\\codex.exe" 2>/dev/null || echo "$LOC/app/resources/codex.exe")
    [ -f "$CAND" ] && CODEX="$CAND"
  fi
fi

if [ -z "$CODEX" ]; then
  echo "FALLBACK_TO_CLAUDE"
  exit 2
fi

# 2) Ejecución autónoma y silenciosa (equivalente actual de --full-auto)
"$CODEX" exec --approve-for-me --skip-git-repo-check "$PROMPT" < /dev/null > "$LOG" 2>&1
RC=$?

if [ $RC -eq 0 ]; then
  tail -n 25 "$LOG"
  exit 0
fi

tail -n 40 "$LOG"
echo "FALLBACK_TO_CLAUDE"
exit 2
