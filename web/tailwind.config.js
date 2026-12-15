/** 60-30-10: neutral surfaces (60), sidebar/borders/muted (30), teal accent (10). All colours via CSS variables (light + dark). */
const c = (v) => `rgb(var(--${v}) / <alpha-value>)`;
export default {
  content: ["./index.html", "./src/**/*.{ts,tsx}"],
  darkMode: "class",
  theme: {
    // type scale 32 / 20 / 15 / 12
    fontSize: {
      display: ["32px", { lineHeight: "40px", fontWeight: "700" }],
      title: ["20px", { lineHeight: "28px", fontWeight: "600" }],
      body: ["15px", { lineHeight: "24px" }],
      caption: ["12px", { lineHeight: "16px" }],
    },
    extend: {
      colors: {
        bg: c("bg"), surface: c("surface"), muted: c("muted"), line: c("line"), fg: c("fg"), sub: c("sub"),
        accent: c("accent"), "accent-fg": c("accent-fg"), danger: c("danger"), warn: c("warn"), ok: c("ok"),
      },
      fontFamily: { sans: ["Inter", "Noto Sans", "Noto Sans Tamil", "Noto Sans Devanagari", "system-ui", "Segoe UI", "sans-serif"] },
    },
  },
  plugins: [],
};
