# ==========================================================================
# Dockerfile — MiniLang Compiler Web IDE
#
# Stage 1 (builder): install flex/bison/gcc/make, build ./compiler.
# Stage 2 (runtime): python:3.11-slim + flask/gunicorn, copy the binary
#                    and the web/ frontend, run gunicorn.
#
# Build:   docker build -t minilang-ide .
# Run:     docker run -p 8000:8000 -e PORT=8000 minilang-ide
# ==========================================================================

# --------------------------------------------------------------------------
# Stage 1: build the C compiler
# --------------------------------------------------------------------------
FROM ubuntu:24.04 AS builder

# flex   - lexer generator          (src/lexer/lexer.l)
# bison  - parser generator         (src/parser/parser.y)
# gcc    - C compiler               (all C sources)
# make   - build driver             (Makefile)
RUN apt-get update && apt-get install -y --no-install-recommends \
        flex bison gcc make \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /build

# Copy only what the C build needs first, so source-only edits do not
# invalidate the dependency layer (Docker layer caching).
COPY Makefile ./
COPY src/ ./src/

# `make` produces the `compiler` binary at the repository root.
RUN make

# --------------------------------------------------------------------------
# Stage 2: runtime image with Flask + gunicorn
# --------------------------------------------------------------------------
FROM python:3.11-slim

WORKDIR /app

# Python dependencies for the backend.
COPY requirements.txt ./
RUN pip install --no-cache-dir -r requirements.txt

# The compiled compiler binary (from the builder stage) ...
COPY --from=builder /build/compiler /app/compiler

# ... the Flask backend and the static frontend ...
COPY web/ ./web/

# ... and the example programs so the IDE's docs stay self-contained.
COPY examples/ ./examples/

# The backend runs ./compiler relative to the repository root (/app).
ENV COMPILER_PATH=/app/compiler \
    PORT=8000

EXPOSE 8000

# Production WSGI server.  web.app:app == web/app.py :: app
# $PORT is provided by the platform (Render, Railway, Heroku) or the -e flag.
CMD ["sh", "-c", "gunicorn --bind 0.0.0.0:${PORT:-8000} --workers 2 --timeout 30 web.app:app"]
