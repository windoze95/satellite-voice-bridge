// The satellite seam. Anything that can produce command audio implements this:
// today a WAV file (dev/testing), later the Satellite1 over the ESPHome native
// API. Frames are PCM16 mono at the Realtime API's 24 kHz input rate.

export interface AudioSource {
  /** Stable identifier; satellite ids map to areas via the `satellites:` config. */
  readonly id: string;
  readonly kind: 'wav' | 'satellite';
  /** The physical button release commits this source's audio. */
  readonly pushToTalk?: boolean;
  /**
   * PCM16 mono 24 kHz frames. The iterator ends when the source is exhausted
   * or stop() is called (e.g. server VAD detected end of speech).
   */
  frames(): AsyncIterable<Buffer>;
  /** Notify live sources when Realtime VAD first detects speech. */
  speechStarted?(): void;
  /**
   * True when a follow-up listening window closed with nothing said. Nobody
   * spoke, so there is no command here to refuse, record, or report — the
   * pipeline ends immediately and writes no telemetry row.
   */
  readonly expired?: boolean;
  /** Stop producing frames; must be idempotent. */
  stop(): void;
}
