#!/usr/bin/env bash
# Notificador final. Uso: bash .claude/notify.sh "<mensaje>"
MSG="${1:-Startup Studio AI: tarea terminada}"
TITLE="Startup Studio AI"

if command -v powershell.exe >/dev/null 2>&1; then
  # Windows / WSL / Git Bash: MessageBox en primer plano (escapa comillas simples)
  SAFE=${MSG//\'/\'\'}
  powershell.exe -NoProfile -Command "[System.Media.SystemSounds]::Exclamation.Play(); Add-Type -AssemblyName PresentationFramework; [System.Windows.MessageBox]::Show('$SAFE','$TITLE') | Out-Null"
elif command -v notify-send >/dev/null 2>&1; then
  notify-send -u critical "$TITLE" "$MSG"
  if command -v paplay >/dev/null 2>&1 && [ -f /usr/share/sounds/freedesktop/stereo/complete.oga ]; then
    paplay /usr/share/sounds/freedesktop/stereo/complete.oga 2>/dev/null &
  elif command -v canberra-gtk-play >/dev/null 2>&1; then
    canberra-gtk-play -i complete 2>/dev/null &
  fi
else
  printf '\a[%s] %s\n' "$TITLE" "$MSG"
fi
