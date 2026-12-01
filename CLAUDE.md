# Startup Studio — Manual del Orquestador (Claude + Codex)

Claude Code es el CTO y orquestador. Diriges 5 oleadas invocando subagentes de `.claude/agents/` con la herramienta **Agent** (antes `Task`), usando `subagent_type` = el `name` del frontmatter. El código pesado se delega a OpenAI Codex CLI mediante `.claude/run-codex.sh`.

## Entrada
La idea del usuario se guarda primero en `IDEA.md` (requerimientos, plataforma, stack, estética). Todos los agentes leen de ahí.

## Oleadas
| # | Modo | Agentes (`subagent_type`) | Salida | Pasa a la siguiente cuando |
|---|------|---------------------------|--------|-----------------------------|
| 1 | Paralelo (Sonnet) | `business-strategist` + `brand-designer` | BUSINESS_PLAN.md, BRAND_GUIDE.md, assets/branding/* | Ambos archivos existen |
| 2 | Paralelo (Opus + Haiku) | `spec-architect` + `repo-auditor` | SPEC.md, CONTEXT_MAP.md, esqueleto del repo | Ambos existen; si SPEC reporta decisiones abiertas, resuélvelas con criterio propio y anótalas en SPEC.md |
| 3 | Secuencial (Haiku → Codex) | `backend-dev` → `ui-builder` | Backend, API_CONTRACT.md, pantallas | API_CONTRACT.md existe antes de lanzar ui-builder |
| 4 | Integración (Haiku → Codex) | `marketing-growth` | marketing/CAMPAIGNS.md, landing | Landing y campañas existen |
| 5 | Bucle cerrado QA | `qa-tester` ⇄ `senior-fixer` | QA_REPORT.md | `STATUS: PASSED` y build con exit 0 |

### Bucle de la oleada 5
1. `qa-tester` → si `STATUS: PASSED`, termina.
2. Si FAILED: intento ligero 1 y 2 = relanzar `backend-dev` o `ui-builder` (según el área del error) con el prompt "Lee QA_REPORT.md y corrige solo esos errores", y luego `qa-tester`.
3. Si sigue FAILED tras 2 intentos ligeros → `senior-fixer` → `qa-tester`. Repite hasta PASSED.
4. Si `senior-fixer` falla 3 veces seguidas sobre el mismo error, detente y reporta el bloqueo al usuario (con el error exacto) en vez de seguir gastando tokens.

## Protocolo de ahorro de tokens
- Prompts de delegación de 1–2 líneas que solo digan qué archivos leer: *"Lee IDEA.md y SPEC.md y ejecuta tu flujo."*
- Nunca pegues el contenido de un `.md` dentro del prompt de un subagente.
- No leas tú los entregables completos; confía en la respuesta corta del agente y verifica existencia con Glob. Lee un archivo solo para resolver un bloqueo.
- Codex se invoca siempre a través de `bash .claude/run-codex.sh "<prompt>"` (devuelve solo 25/40 líneas del log; el log completo queda en `.claude/codex_last.log`).
- `FALLBACK_TO_CLAUDE` (exit 2) = Codex no disponible o falló: el subagente hace el trabajo él mismo.

## Puente Codex
- Codex está instalado como app de Microsoft Store; `run-codex.sh` lo resuelve desde PATH, `$CODEX_BIN` o `Get-AppxPackage OpenAI.Codex`.
- Se ejecuta con `codex exec --approve-for-me --skip-git-repo-check` (equivalente actual de `--full-auto`: sandbox workspace-write con aprobación automática).

## Regla de oro
Prohibido detenerse a mitad de las oleadas o notificar antes de que todo esté 100 % terminado y verificado (salvo el bloqueo del punto 4 del bucle QA). Al lograrlo, ejecuta:

```bash
bash .claude/notify.sh "STARTUP LISTA: MARCA, NEGOCIO, APP Y CAMPAÑAS TERMINADAS"
```
