# Design System — Wilsoft System Monitor

## Visual Direction

Minimal, precision-engineered dark desktop console for real-time systems telemetry. Every pixel serves readability, hierarchy, and zero visual clutter.

## Color Palette

| Token | Hex | Role |
|---|---|---|
| Background | `#080D18` | Root window canvas |
| Surface | `#111827` | Sidebar, primary cards |
| Elevated Surface | `#172033` | Nested readouts, active nav items, badges |
| Primary Accent | `#2563EB` | Active selection, primary utilization bars |
| Secondary Accent | `#60A5FA` | Secondary series, highlights, subtle emphasis |
| Success | `#22C55E` | Nominal utilization & live status indicator |
| Warning | `#F59E0B` | Elevated utilization (default >= 75%) |
| Critical | `#EF4444` | Critical utilization (default >= 90%) & errors |
| Primary Text | `#F8FAFC` | Headings, primary metrics, active controls |
| Secondary Text | `#94A3B8` | Labels, metadata, units, inactive navigation |

A light palette with the same roles is available in Settings; its accents are darker to keep contrast on white.

All color conversions in `pkg/ui` use sRGB-aware helpers (`ui.Color.from_rgb`).

## Typography

- **Interface text:** `Inter` with native system sans-serif fallback (`Segoe UI` on Windows).
- **Numerical readings:** `JetBrains Mono` with native monospace fallback (`Consolas` / `Cascadia Mono` on Windows).
- **Hierarchy:** Clear contrast between large monospaced KPI figures, compact uppercase card labels, and restrained secondary metadata.

## Layout & Spacing

- Fixed-width left sidebar navigation (`220px`) with Wilsoft System Monitor brand header, active section indicator, and host environment badge.
- Fluid main content area with a card grid: two columns when wide, one when narrow. Bars and charts size to their card.
- Consistent spacing rhythm (`8 / 12 / 16 / 20 / 24 px`).
- Rounded card geometry (`12px` outer cards, `8px` nested badges/pills, hairline subtle borders).
- Resizable desktop window with safe minimum dimensions (`760 × 520`), high-DPI aware via `pkg/ui`.

## Components

Defined in `ui/components.blood` and `ui/charts.blood`: cards, section headings, gauges, progress bars, label and value rows, status chips, buttons with tooltips, segmented choices, empty and error states, and line charts.

- An unavailable reading shows its reason, or a dash in tables. It never shows as 0.
- Chart lines break where data is missing.
- Status is written in words as well as shown in colour.

## Motion & Performance

- Lightweight 1-second telemetry refresh cadence (`ui.app.Shell.every`).
- Smooth, GPU-efficient bar/state transitions without continuous idle spinning.
- Respects platform motion preferences (`Full` / `Reduced` / `Instant`).

## Branding

- Official Wilsoft Labs logo must be supplied as a real asset before inclusion; no substitute or recreated mark is rendered.
