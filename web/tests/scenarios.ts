import { readdirSync, readFileSync } from 'node:fs'
import { join } from 'node:path'

export type Expect = Partial<{
  phase: string
  running: boolean
  round: number
  completed: number
  remainingMs: number
  totalMs: number
  timeText: string
  label: string
  toggleLabel: string
  led: string
  screen: string
  focusMin: number
  shortMin: number
  longMin: number
  roundsTotal: number
  pomodoros: number
  autoBreak: boolean
  autoFocus: boolean
}>

export interface Step {
  at: number
  event?: 'START' | 'PAUSE' | 'RESET' | 'SKIP'
  action?: string
  expect?: Expect
}

export interface Scenario {
  name: string
  config?: { focus: number; short: number; long: number; rounds: number; autoBreak?: boolean; autoFocus?: boolean }
  steps: Step[]
}

const dir = join(import.meta.dirname, '..', '..', 'shared', 'scenarios')

export function loadScenarios(): { file: string; scenario: Scenario }[] {
  return readdirSync(dir)
    .filter((f) => f.endsWith('.json'))
    .sort()
    .map((file) => ({ file, scenario: JSON.parse(readFileSync(join(dir, file), 'utf8')) as Scenario }))
}
