import { lazy, Suspense } from "react";
import { Navigate, Route, Routes } from "react-router-dom";
import { AppShell } from "./components/AppShell";
import { Skeleton } from "./components/ui";
import { useAuth } from "./lib/auth";
import Alerts from "./pages/Alerts";
import Audit from "./pages/Audit";
const ChildProfile = lazy(() => import("./pages/ChildProfile"));
import Children from "./pages/Children";
import Dashboard from "./pages/Dashboard";
import DeviceQA from "./pages/DeviceQA";
import Devices from "./pages/Devices";
import Landing from "./pages/Landing";
import Login from "./pages/Login";
import { ParentLogin } from "./pages/Parent";
const ParentHome = lazy(() => import("./pages/Parent").then((m) => ({ default: m.ParentHome })));
const Fallback = <div className="grid gap-4 p-8"><Skeleton className="h-10 w-48" /><Skeleton className="h-64" /></div>;

function Staff() {
  const { me, loading } = useAuth();
  if (loading) return <div className="grid gap-4 p-8"><Skeleton className="h-10 w-48" /><Skeleton className="h-40" /></div>;
  if (!me) return <Navigate to="/welcome" replace />;
  if (me.role === "parent") return <Navigate to="/parent/home" replace />;
  return <AppShell />;
}

export default function App() {
  return (
    <Routes>
      <Route path="/welcome" element={<Landing />} />
      <Route path="/login" element={<Login />} />
      <Route path="/parent" element={<ParentLogin />} />
      <Route path="/parent/home" element={<Suspense fallback={Fallback}><ParentHome /></Suspense>} />
      <Route element={<Staff />}>
        <Route index element={<Dashboard />} />
        <Route path="alerts" element={<Alerts />} />
        <Route path="children" element={<Children />} />
        <Route path="children/:id" element={<Suspense fallback={Fallback}><ChildProfile /></Suspense>} />
        <Route path="devices" element={<Devices />} />
        <Route path="qa" element={<DeviceQA />} />
        <Route path="audit" element={<Audit />} />
      </Route>
      <Route path="*" element={<Navigate to="/" replace />} />
    </Routes>
  );
}
