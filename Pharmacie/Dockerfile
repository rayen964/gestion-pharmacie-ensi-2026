FROM debian:bookworm-slim
WORKDIR /app
RUN apt-get update && apt-get install -y --no-install-recommends gcc libc6-dev && rm -rf /var/lib/apt/lists/*
COPY . .
RUN gcc -std=c99 -O2 -Wall -Wextra -Werror -pedantic utils.c lot.c medicament.c historique.c vente.c stats.c sauvegarde.c coherence.c web.c -o pharmacie_web
ENV PORT=10000
EXPOSE 10000
CMD ["./pharmacie_web"]
