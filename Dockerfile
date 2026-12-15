# One image for both instances; the instance is chosen by environment variables.  (UNTESTED here: Docker was not available.)
FROM node:22-slim AS web
WORKDIR /w
COPY web/package.json web/package-lock.json ./
RUN npm ci --no-audit --no-fund
COPY web/ .
RUN npm run build

FROM python:3.12-slim
WORKDIR /app
COPY backend/requirements.txt backend/requirements-prod.txt backend/
RUN pip install --no-cache-dir -r backend/requirements-prod.txt
COPY backend backend
COPY --from=web /w/dist web/dist
WORKDIR /app/backend
COPY deploy/entrypoint.sh /entrypoint.sh
RUN chmod +x /entrypoint.sh && useradd -m nd && chown -R nd /app
USER nd
EXPOSE 8000
ENTRYPOINT ["/entrypoint.sh"]
