"use client";

import Link from "next/link";
import { ArrowRight } from "lucide-react";

export default function Home() {
  return (
    <div className="min-h-screen bg-white text-black font-mono selection:bg-black selection:text-white flex flex-col">

      {/* Utility Nav */}
      <nav className="border-b border-black flex justify-between tracking-tight text-xs uppercase p-4">
        <div>FallGuardian_CSI_Node</div>
        <div className="flex gap-4">
          <Link href="/utils" className="hover:underline">Utils</Link>
          <span className="text-gray-400 cursor-not-allowed">Docs</span>
        </div>
      </nav>

      {/* Main Content */}
      <main className="flex-1 flex flex-col border-x border-black max-w-5xl w-full mx-auto relative divide-y divide-black">

        {/* Header Block */}
        <section className="p-8 md:p-16 flex flex-col justify-center min-h-[50vh]">
          <h1 className="text-4xl md:text-6xl tracking-tighter leading-none mb-6 font-medium">
            Raw WiFi Channel State Information.
          </h1>
          <p className="max-w-2xl text-sm leading-relaxed mb-10 text-gray-700">
            A brutalist interface for inspecting low-level 802.11n/ac subcarrier data.
            Connects directly to the FallGuardian ESP32 node via SSE. No gradients. No bloat. Just the data stream.
          </p>
          <div>
            <Link
              href="/utils"
              className="inline-flex items-center text-sm uppercase tracking-tight border border-black px-6 py-3 hover:bg-black hover:text-white transition-colors"
            >
              Initialize Dashboard
              <ArrowRight className="w-4 h-4 ml-2" />
            </Link>
          </div>
        </section>

        {/* Info Grid */}
        <section className="grid grid-cols-1 md:grid-cols-3 divide-y md:divide-y-0 md:divide-x divide-black">
          <div className="p-8">
            <h3 className="text-xs uppercase tracking-tight mb-4 border-b border-black inline-block pb-1">Stream</h3>
            <p className="text-sm text-gray-700">Direct Server-Sent Events (SSE) connection handling live subcarrier packets at 10-100Hz.</p>
          </div>
          <div className="p-8">
            <h3 className="text-xs uppercase tracking-tight mb-4 border-b border-black inline-block pb-1">Render</h3>
            <p className="text-sm text-gray-700">Hardware-accelerated Recharts rendering for Amplitude and I/Q Phase constellations.</p>
          </div>
          <div className="p-8">
            <h3 className="text-xs uppercase tracking-tight mb-4 border-b border-black inline-block pb-1">Telemetry</h3>
            <p className="text-sm text-gray-700">Continuous tracking of RSSI, Noise Floor, Signal Quality (MCS), and active physical metrics.</p>
          </div>
        </section>

      </main>

      <footer className="border-t border-black p-4 text-xs text-center text-gray-500 uppercase tracking-tight">
        system.status: online
      </footer>
    </div>
  );
}
