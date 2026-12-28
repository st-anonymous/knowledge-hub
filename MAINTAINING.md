# Maintaining the hub

The hub is a static site: `index.html` renders Markdown pages from `content/`, listed in `content/manifest.json`. Each page entry has a `reviewed` date (YYYY-MM-DD) that the viewer shows as "Last reviewed".

## Monthly refresh procedure

1. For each area, check facts that change against official sources: release notes and docs for Kafka, PostgreSQL, Redis, Kubernetes, Elasticsearch, Cassandra, Flink, Spark, Java (OpenJDK JEPs and release notes), Spring Boot and Spring Framework, and the AI pages (Anthropic docs for model names, SDK usage and API features; vector database docs).
2. Look for: version numbers and defaults, deprecated or removed features, new features interviewers now ask about, renamed APIs, and claims phrased as "currently" or "being developed".
3. Edit only what is out of date. Keep the page structure, `:::q[level]` blocks, cross-links `[text](#page-id)` and mermaid diagrams (no semicolons in sequence messages; quote labels with parentheses).
4. If you change code in `code/`, re-run it: Java 25 (the current LTS, which the Java pages target) `javac -Xlint:all` then `java -ea` (`StructuredDemo.java` also needs `--enable-preview`, and `StringJoinBenchmark.java` needs a JMH project); C++20 `g++ -std=c++20 -Wall -Wextra -fsanitize=address,undefined`; Python 3 with numpy. Then refill the page section from the code with `tools/fill.py` if the page was generated from it.
5. Set `reviewed` to today's date for every page you checked (changed or not) in `content/manifest.json`.
6. Run `python3 tools/validate.py` from the repo root. It must print "all good".
7. Commit with a message that lists what changed per area, and append a dated entry to `CHANGELOG.md`.
