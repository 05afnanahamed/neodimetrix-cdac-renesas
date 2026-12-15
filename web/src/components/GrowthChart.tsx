import { CartesianGrid, ComposedChart, Legend, Line, ResponsiveContainer, Scatter, Tooltip, XAxis, YAxis } from "recharts";

export type Curves = { x: number[]; sd: Record<string, number[]> };
export type Pt = { x: number; y: number };

// Distinct dash patterns so the bands are readable without colour (WCAG: never colour alone).
const STYLE: Record<string, { dash?: string; w: number; color: string; label: string }> = {
  "3": { dash: "8 4", w: 1.5, color: "rgb(var(--danger))", label: "+3 SD" },
  "2": { dash: "3 3", w: 1.25, color: "rgb(var(--warn))", label: "+2 SD" },
  "1": { dash: "1 3", w: 1, color: "rgb(var(--sub))", label: "+1 SD" },
  "0": { w: 2, color: "rgb(var(--accent))", label: "Median" },
  "-1": { dash: "1 3", w: 1, color: "rgb(var(--sub))", label: "-1 SD" },
  "-2": { dash: "3 3", w: 1.25, color: "rgb(var(--warn))", label: "-2 SD" },
  "-3": { dash: "8 4", w: 1.5, color: "rgb(var(--danger))", label: "-3 SD" },
};

export function GrowthChart({ curves, points, xLabel, yLabel, title, summary, unit }: {
  curves: Curves; points: Pt[]; xLabel: string; yLabel: string; title: string; summary: string; unit: string;
}) {
  const keys = ["3", "2", "1", "0", "-1", "-2", "-3"];
  const series = keys.map((k) => ({ k, data: curves.x.map((x, i) => ({ x, y: curves.sd[k][i] })) }));
  const xs = [...curves.x, ...points.map((p) => p.x)];
  const dom: [number, number] = [Math.floor(Math.min(...curves.x)), Math.ceil(Math.max(...curves.x))];
  return (
    <figure className="m-0">
      <figcaption className="mb-2 flex flex-wrap items-baseline justify-between gap-2">
        <span className="text-title">{title}</span>
        <span className="text-caption text-sub">{summary}</span>
      </figcaption>
      <div role="img" aria-label={`${title}. ${summary}. The data table below lists every point.`} className="h-80 w-full">
        <ResponsiveContainer>
          <ComposedChart margin={{ top: 8, right: 16, bottom: 24, left: 8 }}>
            <CartesianGrid strokeDasharray="0" />
            <XAxis type="number" dataKey="x" domain={dom} allowDataOverflow tickCount={8} label={{ value: xLabel, position: "insideBottom", offset: -12 }} />
            <YAxis type="number" dataKey="y" domain={["auto", "auto"]} label={{ value: yLabel, angle: -90, position: "insideLeft" }} />
            <Tooltip formatter={(v: any) => (typeof v === "number" ? v.toFixed(2) + " " + unit : v)} labelFormatter={(l) => `${xLabel}: ${l}`} />
            <Legend verticalAlign="top" height={28} payload={[{ value: "Child", type: "circle", id: "c", color: "rgb(var(--fg))" }, ...["3", "2", "0", "-2", "-3"].map((k) => ({ value: STYLE[k].label, type: "line" as const, id: k, color: STYLE[k].color }))]} />
            {series.map((s) => (
              <Line key={s.k} data={s.data} dataKey="y" name={STYLE[s.k].label} type="monotone" dot={false} isAnimationActive={false}
                stroke={STYLE[s.k].color} strokeWidth={STYLE[s.k].w} strokeDasharray={STYLE[s.k].dash} legendType="none" />
            ))}
            <Line data={points} dataKey="y" name="Child" stroke="rgb(var(--fg))" strokeWidth={2} isAnimationActive={false}
              dot={{ r: 4, fill: "rgb(var(--surface))", stroke: "rgb(var(--fg))", strokeWidth: 2 }} activeDot={{ r: 6 }} legendType="none" />
            <Scatter data={points.slice(-1)} dataKey="y" fill="rgb(var(--fg))" isAnimationActive={false} legendType="none" />
          </ComposedChart>
        </ResponsiveContainer>
      </div>
      <p className="mt-1 text-caption text-sub">{xs.length ? "Dashed lines are WHO reference bands: -3/-2 SD and +2/+3 SD." : ""}</p>
    </figure>
  );
}
