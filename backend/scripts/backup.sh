#!/bin/sh
# cron example (daily 02:00):  0 2 * * * cd /app/backend && sh scripts/backup.sh
cd "$(dirname "$0")/.." && python -m scripts.backup
