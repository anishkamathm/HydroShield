export interface Settings {tdsGood:number;tdsMax:number;clarityGood:number;clarityMin:number;staleSeconds:number}
export interface Payload {deviceId:string;temperature:number|null;tds:number|null;clarity:number|null;alert:boolean;temperatureValid:boolean;tdsValid:boolean;clarityValid:boolean}
export const DEFAULTS:Readonly<Settings>;
export function validSettings(s:unknown):s is Settings;
export function validatePayload(v:unknown):Payload|null;
export function assess(r:unknown,s?:Settings,now?:number,checkAge?:boolean):'good'|'caution'|'poor'|'unknown';
export function reasons(r:unknown,s?:Settings):string[];
export function demoReading(kind?:string,time?:number,i?:number):unknown;
export function demoHistory(kind?:string,now?:number,span?:number,count?:number):unknown[];
export function csv(readings:unknown[],s?:Settings):string;
export const STATUS:Record<string,{title:string;label:string;text:string}>;
