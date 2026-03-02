"use client";

import { useState, useEffect, useCallback, useRef } from "react";

export interface CSIFrame {
  type: string;
  role: string;
  mac: string;
  rssi: number;
  rate: number;
  sig_mode: number;
  mcs: number;
  bandwidth: number;
  noise_floor: number;
  ampdu_cnt: number;
  channel: number;
  timestamp: string;
  len: number;
  rawIQ: number[];
  amplitudes: { index: number; subcarrier: number; amplitude: number }[];
  phases: { index: number; subcarrier: number; i: number; q: number; phase: number }[];
}

export function useCSIStream() {
  const [ip, setIp] = useState<string>("192.168.1.10");
  const [csiData, setCsiData] = useState<CSIFrame | null>(null);
  const [history, setHistory] = useState<CSIFrame[]>([]);
  const [isConnected, setIsConnected] = useState(false);
  const eventSourceRef = useRef<EventSource | null>(null);
  const lastUpdateRef = useRef<number>(0);

  const connect = useCallback((targetIp: string) => {
    if (eventSourceRef.current) {
      eventSourceRef.current.close();
    }
    setIp(targetIp);
    const url = `http://${targetIp}/stream`;
    console.log("Connecting to", url);
    const es = new EventSource(url);

    es.onopen = () => {
      console.log("SSE Connected");
      setIsConnected(true);
    };

    es.onmessage = (event) => {
      try {
        const rawStr = event.data;
        if (!rawStr || !rawStr.startsWith("CSI_DATA")) return;

        const openBracket = rawStr.indexOf("[");
        if (openBracket === -1) return;

        const metadataPart = rawStr.substring(0, openBracket).split(",");
        const iqRaw = rawStr.substring(openBracket + 1, rawStr.indexOf("]")).trim().split(/\s+/).map(Number);

        const frame: CSIFrame = {
          type: metadataPart[0],
          role: metadataPart[1],
          mac: metadataPart[2],
          rssi: parseInt(metadataPart[3]),
          rate: parseInt(metadataPart[4]),
          sig_mode: parseInt(metadataPart[5]),
          mcs: parseInt(metadataPart[6]),
          bandwidth: parseInt(metadataPart[7]),
          noise_floor: parseInt(metadataPart[14]),
          ampdu_cnt: parseInt(metadataPart[15]),
          channel: parseInt(metadataPart[16]),
          timestamp: metadataPart[18],
          len: parseInt(metadataPart[22]),
          rawIQ: iqRaw,
          amplitudes: [],
          phases: []
        };

        for (let i = 0; i < iqRaw.length - 1; i += 2) {
          const I = iqRaw[i];
          const Q = iqRaw[i + 1];
          const subcarrierIdx = i / 2;
          const amp = Math.sqrt(I * I + Q * Q);
          const ph = Math.atan2(Q, I);

          frame.amplitudes.push({ index: i, subcarrier: subcarrierIdx, amplitude: amp });
          frame.phases.push({ index: i, subcarrier: subcarrierIdx, i: I, q: Q, phase: ph });
        }

        // Throttle React state updates to ~50fps (20ms) for high-speed oscilloscope feel
        const now = Date.now();
        if (now - lastUpdateRef.current > 20) {
          setCsiData(frame);
          setHistory((prev) => {
            const next = [...prev, frame];
            if (next.length > 50) next.shift();
            return next;
          });
          lastUpdateRef.current = now;
        }

      } catch (err) {
        // silent fail for partial packets
      }
    };

    es.onerror = (err) => {
      console.error("SSE Error", err);
      setIsConnected(false);
      es.close();
    };

    eventSourceRef.current = es;
  }, []);

  const disconnect = useCallback(() => {
    if (eventSourceRef.current) {
      eventSourceRef.current.close();
      eventSourceRef.current = null;
    }
    setIsConnected(false);
  }, []);

  useEffect(() => {
    return () => {
      if (eventSourceRef.current) {
        eventSourceRef.current.close();
      }
    };
  }, []);

  return { ip, csiData, history, isConnected, connect, disconnect };
}
