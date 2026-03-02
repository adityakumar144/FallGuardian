"use client";

import { useCSIStream } from "@/hooks/useCSIStream";
import { LineChart, Line, XAxis, YAxis, Tooltip, ResponsiveContainer, ScatterChart, Scatter, CartesianGrid, ZAxis } from "recharts";
import { useState } from "react";
import Link from "next/link";
import { ArrowLeft } from "lucide-react";

export default function UtilsPage() {
    const { ip: currentIp, csiData, isConnected, connect, disconnect } = useCSIStream();
    const [ipInput, setIpInput] = useState(currentIp);
    const [isSmoothed, setIsSmoothed] = useState(false);

    return (
        <div className="min-h-screen bg-white text-black font-mono selection:bg-black selection:text-white flex flex-col">

            {/* Top Nav */}
            <nav className="border-b border-black flex items-center justify-between p-4 text-xs tracking-tight uppercase">
                <div className="flex items-center gap-4">
                    <Link href="/" className="hover:underline flex items-center gap-1">
                        <ArrowLeft className="w-3 h-3" /> Back
                    </Link>
                    <span className="text-gray-400">/</span>
                    <span>FallGuardian_CSI_Node</span>
                    <span className="text-gray-400">/</span>
                    <span className="font-semibold">Dashboard</span>
                </div>
                <div className="flex items-center gap-6">
                    {/* Render Mode Toggle */}
                    <div className="flex items-center gap-2 border-r border-black pr-6">
                        <span className="text-gray-500">Render:</span>
                        <div className="flex border border-black text-[10px]">
                            <button
                                onClick={() => setIsSmoothed(false)}
                                className={`px-2 py-0.5 transition-colors ${!isSmoothed ? "bg-black text-white" : "hover:bg-gray-100"}`}
                            >
                                RAW
                            </button>
                            <button
                                onClick={() => setIsSmoothed(true)}
                                className={`px-2 py-0.5 border-l border-black transition-colors ${isSmoothed ? "bg-black text-white" : "hover:bg-gray-100"}`}
                            >
                                DAMPENED
                            </button>
                        </div>
                    </div>

                    <div className="flex items-center gap-3">
                        <span className="text-gray-500">Target IP:</span>
                        <input
                            className="border-b border-black bg-transparent outline-none w-32 px-1 focus:bg-gray-100 transition-colors"
                            value={ipInput}
                            onChange={(e) => setIpInput(e.target.value)}
                            placeholder="192.168.1.10"
                        />
                        {isConnected ? (
                            <button
                                onClick={disconnect}
                                className="border border-black px-3 py-1 bg-black text-white hover:bg-white hover:text-black transition-colors"
                            >
                                Disconnect
                            </button>
                        ) : (
                            <button
                                onClick={() => connect(ipInput)}
                                className="border border-black px-3 py-1 hover:bg-black hover:text-white transition-colors"
                            >
                                Connect
                            </button>
                        )}
                    </div>
                </div>
            </nav>

            {/* Main Grid */}
            <main className="flex-1 border-x border-black max-w-7xl w-full mx-auto grid grid-cols-1 md:grid-cols-4 divide-y md:divide-y-0 md:divide-x divide-black">

                {/* Left Sidebar - Telemetry */}
                <aside className="col-span-1 flex flex-col divide-y divide-black">
                    <div className="p-4 bg-gray-50 flex items-center justify-between border-b border-black">
                        <span className="text-xs uppercase tracking-tight font-semibold">Status</span>
                        <span className={`w-2 h-2 rounded-full ${isConnected ? "bg-green-500" : "bg-red-500"}`} />
                    </div>

                    <div className="p-4">
                        <h3 className="text-[10px] text-gray-500 uppercase tracking-widest mb-1">RSSI</h3>
                        <div className="text-3xl tracking-tighter">{csiData?.rssi || "--"} <span className="text-sm tracking-normal">dBm</span></div>
                    </div>

                    <div className="p-4">
                        <h3 className="text-[10px] text-gray-500 uppercase tracking-widest mb-1">Noise Floor</h3>
                        <div className="text-3xl tracking-tighter">{csiData?.noise_floor || "--"}</div>
                    </div>

                    <div className="p-4">
                        <h3 className="text-[10px] text-gray-500 uppercase tracking-widest mb-1">Rate / MCS</h3>
                        <div className="text-3xl tracking-tighter">{csiData?.rate || "--"} <span className="text-sm tracking-normal">/ {csiData?.mcs || "-"}</span></div>
                    </div>

                    <div className="p-4">
                        <h3 className="text-[10px] text-gray-500 uppercase tracking-widest mb-1">Source MAC</h3>
                        <div className="text-lg tracking-tight truncate">{csiData?.mac || "--:--:--:--:--:--"}</div>
                    </div>

                    <div className="p-4 flex-1">
                        <h3 className="text-[10px] text-gray-500 uppercase tracking-widest mb-1">Packet Length</h3>
                        <div className="text-lg tracking-tight">{csiData?.len || "--"} bytes</div>
                    </div>
                </aside>

                {/* Right Area - Charts */}
                <section className="col-span-3 flex flex-col divide-y divide-black bg-gray-50/50">

                    {/* Amplitude Chart */}
                    <div className="flex-1 min-h-[400px] flex flex-col">
                        <div className="p-3 border-b border-black flex justify-between items-center bg-white">
                            <h2 className="text-xs uppercase tracking-tight font-semibold">Live Subcarrier Amplitude</h2>
                            <span className="text-[10px] text-gray-500 border border-gray-300 px-2 py-0.5">2D Line Chart</span>
                        </div>
                        <div className="flex-1 p-4">
                            {csiData ? (
                                <ResponsiveContainer width="100%" height="100%">
                                    <LineChart data={csiData.amplitudes} margin={{ top: 10, right: 10, left: -20, bottom: 0 }}>
                                        <CartesianGrid strokeDasharray="1 1" stroke="#e5e7eb" vertical={false} />
                                        <XAxis dataKey="subcarrier" stroke="#000" tick={{ fill: "#000", fontSize: 10 }} tickLine={false} axisLine={false} />
                                        <YAxis stroke="#000" tick={{ fill: "#000", fontSize: 10 }} tickLine={false} axisLine={false} />
                                        <Tooltip
                                            contentStyle={{ backgroundColor: "#fff", border: "1px solid #000", borderRadius: "0px", fontSize: "12px" }}
                                            itemStyle={{ color: "#000" }}
                                            isAnimationActive={false}
                                        />
                                        <Line
                                            type="step"
                                            dataKey="amplitude"
                                            stroke="#000"
                                            strokeWidth={1}
                                            dot={false}
                                            isAnimationActive={isSmoothed}
                                            animationDuration={isSmoothed ? 300 : 0}
                                            animationEasing="ease-out"
                                        />
                                    </LineChart>
                                </ResponsiveContainer>
                            ) : (
                                <div className="h-full flex items-center justify-center text-xs text-gray-400 uppercase tracking-widest">
                                    Awaiting Data Stream
                                </div>
                            )}
                        </div>
                    </div>

                    {/* I/Q Phase Chart */}
                    <div className="flex-1 min-h-[400px] flex flex-col">
                        <div className="p-3 border-b border-black flex justify-between items-center bg-white">
                            <h2 className="text-xs uppercase tracking-tight font-semibold">I/Q Constellation (Phase)</h2>
                            <span className="text-[10px] text-gray-500 border border-gray-300 px-2 py-0.5">Polar Scatter</span>
                        </div>
                        <div className="flex-1 p-4">
                            {csiData ? (
                                <ResponsiveContainer width="100%" height="100%">
                                    <ScatterChart margin={{ top: 10, right: 10, left: -30, bottom: 0 }}>
                                        <CartesianGrid strokeDasharray="1 1" stroke="#e5e7eb" />
                                        <XAxis type="number" dataKey="i" name="I" stroke="#000" tick={{ fill: "#000", fontSize: 10 }} domain={[-128, 128]} tickLine={false} axisLine={false} />
                                        <YAxis type="number" dataKey="q" name="Q" stroke="#000" tick={{ fill: "#000", fontSize: 10 }} domain={[-128, 128]} tickLine={false} axisLine={false} />
                                        <ZAxis type="number" range={[15, 15]} />
                                        <Tooltip
                                            cursor={{ strokeDasharray: '1 1', stroke: '#000' }}
                                            contentStyle={{ backgroundColor: "#fff", border: "1px solid #000", borderRadius: "0px", fontSize: "12px" }}
                                            isAnimationActive={false}
                                        />
                                        <Scatter
                                            name="I/Q Data"
                                            data={csiData.phases}
                                            fill="#000"
                                            isAnimationActive={isSmoothed}
                                            animationDuration={isSmoothed ? 300 : 0}
                                            animationEasing="ease-out"
                                        />
                                    </ScatterChart>
                                </ResponsiveContainer>
                            ) : (
                                <div className="h-full flex items-center justify-center text-xs text-gray-400 uppercase tracking-widest">
                                    Awaiting Data Stream
                                </div>
                            )}
                        </div>
                    </div>

                </section>
            </main>

        </div>
    );
}
