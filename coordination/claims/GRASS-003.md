# GRASS-003

- Status: review
- Agent: Codex (GPT-5)
- Platform: Windows 11 / Codex
- Branch: agent/GRASS-003-terrain-generation
- Started: 2026-09-20T08:16:48-03:00
- Updated: 2026-09-20T08:49:19-03:00
- Depends on: GRASS-002
- Files:
  - examples/grass-003-terrain-generation/**
  - tools/package-grass-003.ps1
  - docs/plans/hyrule-field-dynamic-vegetation/grass-003-generation.md
  - coordination/claims/GRASS-003.md
  - coordination/handoffs/GRASS-003.md
- Goal:
  - Gerar candidatos por scene/chunk com seed versionada e deterministica.
  - Aplicar mascara de laboratorio antes das consultas de terreno.
  - Rejeitar agua, inclinacao e superficies dinamicas sem aumentar o teto de 25 draws do GRASS-002.
