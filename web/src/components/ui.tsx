import * as Dialog from "@radix-ui/react-dialog";
import * as Popover from "@radix-ui/react-popover";
import { cva, type VariantProps } from "class-variance-authority";
import { clsx, type ClassValue } from "clsx";
import { twMerge } from "tailwind-merge";
import { AlertOctagon, AlertTriangle, CheckCircle2, Eye, HelpCircle, Info, TrendingDown, X } from "lucide-react";
import { createContext, forwardRef, ReactNode, useCallback, useContext, useState } from "react";

export const cn = (...a: ClassValue[]) => twMerge(clsx(a));

/* ---------- Button (44px min touch target) ---------- */
const btn = cva(
  "inline-flex min-h-11 min-w-11 items-center justify-center gap-2 rounded-md px-4 text-body font-medium transition-colors disabled:cursor-not-allowed disabled:opacity-50",
  {
    variants: {
      v: {
        primary: "bg-accent text-accent-fg hover:opacity-90",
        outline: "border border-line bg-surface text-fg hover:bg-muted",
        ghost: "text-fg hover:bg-muted",
        danger: "bg-danger text-surface hover:opacity-90",
      },
    },
    defaultVariants: { v: "primary" },
  }
);
export const Button = forwardRef<HTMLButtonElement, React.ButtonHTMLAttributes<HTMLButtonElement> & VariantProps<typeof btn>>(
  ({ className, v, ...p }, ref) => <button ref={ref} className={cn(btn({ v }), className)} {...p} />
);

/* ---------- Layout bits ---------- */
export const Card = ({ className, ...p }: React.HTMLAttributes<HTMLDivElement>) => (
  <div className={cn("rounded-lg border border-line bg-surface p-4 md:p-6", className)} {...p} />
);
export const Skeleton = ({ className }: { className?: string }) => <div className={cn("skeleton h-6 w-full", className)} aria-hidden />;
export const PageTitle = ({ title, children }: { title: string; children?: ReactNode }) => (
  <div className="mb-6 flex flex-wrap items-center justify-between gap-4">
    <h1 className="text-display">{title}</h1>
    <div className="flex flex-wrap items-center gap-2">{children}</div>
  </div>
);
export function EmptyState({ icon, title, text, action }: { icon?: ReactNode; title: string; text: string; action?: ReactNode }) {
  return (
    <div className="flex flex-col items-center gap-4 rounded-lg border border-dashed border-line p-8 text-center">
      <div className="text-sub">{icon}</div>
      <div className="text-title">{title}</div>
      <p className="max-w-md text-sub">{text}</p>
      {action}
    </div>
  );
}

/* ---------- Status badge: icon + text, never colour alone ---------- */
const S: Record<string, { label: string; cls: string; Icon: any }> = {
  sam: { label: "Severe (SAM)", cls: "text-danger bg-danger/10 border-danger/40", Icon: AlertOctagon },
  mam: { label: "Moderate (MAM)", cls: "text-warn bg-warn/10 border-warn/40", Icon: AlertTriangle },
  normal: { label: "Normal", cls: "text-ok bg-ok/10 border-ok/40", Icon: CheckCircle2 },
  unknown: { label: "Needs sex / DOB", cls: "text-sub bg-muted border-line", Icon: HelpCircle },
  none: { label: "No visit", cls: "text-sub bg-muted border-line", Icon: HelpCircle },
  trend: { label: "Trend warning", cls: "text-warn bg-warn/10 border-warn/40", Icon: TrendingDown },
  watch: { label: "Watch", cls: "text-sub bg-muted border-line", Icon: Eye },   // early watch: small z drop, informational, no alert
};
export function StatusBadge({ status, className }: { status: string; className?: string }) {
  const s = S[status] || S.unknown;
  return (
    <span className={cn("inline-flex items-center gap-1 rounded-full border px-2 py-1 text-caption font-medium", s.cls, className)}>
      <s.Icon size={14} aria-hidden /> {s.label}
    </span>
  );
}

/* ---------- Forms ---------- */
export const Input = forwardRef<HTMLInputElement, React.InputHTMLAttributes<HTMLInputElement>>(({ className, ...p }, ref) => (
  <input ref={ref} className={cn("min-h-11 w-full rounded-md border border-line bg-surface px-4 text-body placeholder:text-sub", className)} {...p} />
));
export const Select = forwardRef<HTMLSelectElement, React.SelectHTMLAttributes<HTMLSelectElement>>(({ className, ...p }, ref) => (
  <select ref={ref} className={cn("min-h-11 rounded-md border border-line bg-surface px-4 text-body", className)} {...p} />
));
export function Field({ label, hint, children }: { label: string; hint?: string; children: ReactNode }) {
  return (
    <label className="grid gap-1">
      <span className="text-caption font-medium text-sub">{label}</span>
      {children}
      {hint && <span className="text-caption text-sub">{hint}</span>}
    </label>
  );
}

/* ---------- Modal (blocking actions only) & popover (light context) ---------- */
export function Modal({ open, onOpenChange, title, children, description }: { open: boolean; onOpenChange: (o: boolean) => void; title: string; description?: string; children: ReactNode }) {
  return (
    <Dialog.Root open={open} onOpenChange={onOpenChange}>
      <Dialog.Portal>
        <Dialog.Overlay className="fixed inset-0 z-40 bg-black/50" />
        <Dialog.Content className="fixed left-1/2 top-1/2 z-50 max-h-[90vh] w-[calc(100vw-32px)] max-w-lg -translate-x-1/2 -translate-y-1/2 overflow-y-auto rounded-lg border border-line bg-surface p-6 shadow-xl">
          <div className="mb-4 flex items-start justify-between gap-4">
            <Dialog.Title className="text-title">{title}</Dialog.Title>
            <Dialog.Close asChild><Button v="ghost" aria-label="Close"><X size={18} /></Button></Dialog.Close>
          </div>
          {description ? <Dialog.Description className="mb-4 text-sub">{description}</Dialog.Description> : <Dialog.Description className="sr-only">{title}</Dialog.Description>}
          {children}
        </Dialog.Content>
      </Dialog.Portal>
    </Dialog.Root>
  );
}
export function InfoPopover({ label, children }: { label: string; children: ReactNode }) {
  return (
    <Popover.Root>
      <Popover.Trigger asChild><button aria-label={label} className="inline-flex min-h-11 min-w-11 items-center justify-center rounded-md text-sub hover:bg-muted"><Info size={16} /></button></Popover.Trigger>
      <Popover.Portal>
        <Popover.Content sideOffset={4} className="z-50 max-w-xs rounded-md border border-line bg-surface p-4 text-caption shadow-lg">{children}<Popover.Arrow className="fill-line" /></Popover.Content>
      </Popover.Portal>
    </Popover.Root>
  );
}

/* ---------- Toasts (polite live region) ---------- */
type Toast = { id: number; text: string; kind: "ok" | "err" };
const ToastCtx = createContext<(text: string, kind?: "ok" | "err") => void>(() => {});
export const useToast = () => useContext(ToastCtx);
export function ToastProvider({ children }: { children: ReactNode }) {
  const [list, setList] = useState<Toast[]>([]);
  const push = useCallback((text: string, kind: "ok" | "err" = "ok") => {
    const id = Date.now() + Math.random();
    setList((l) => [...l, { id, text, kind }]);
    setTimeout(() => setList((l) => l.filter((x) => x.id !== id)), 4500);
  }, []);
  return (
    <ToastCtx.Provider value={push}>
      {children}
      <div role="status" aria-live="polite" className="pointer-events-none fixed bottom-4 right-4 z-[60] grid max-w-sm gap-2">
        {list.map((t) => (
          <div key={t.id} className={cn("pointer-events-auto flex items-center gap-2 rounded-md border bg-surface p-4 shadow-lg", t.kind === "ok" ? "border-ok/60" : "border-danger/60")}>
            {t.kind === "ok" ? <CheckCircle2 className="text-ok" size={18} aria-hidden /> : <AlertOctagon className="text-danger" size={18} aria-hidden />}
            <span>{t.text}</span>
          </div>
        ))}
      </div>
    </ToastCtx.Provider>
  );
}

export const TableWrap = ({ children }: { children: ReactNode }) => <div className="overflow-x-auto rounded-lg border border-line bg-surface">{children}</div>;
export const th = "px-4 py-2 text-left text-caption font-semibold text-sub whitespace-nowrap";
export const td = "px-4 py-2 border-t border-line whitespace-nowrap";
