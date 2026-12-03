'use client';
import dynamic from 'next/dynamic';
const HydroShield=dynamic(()=>import('../components/LiveApp'),{ssr:false,loading:()=> <main style={{padding:32}}>Loading HydroShield…</main>});
export default function Page(){return <HydroShield/>}
