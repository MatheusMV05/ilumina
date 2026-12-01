import { LampIcon, SignOutIcon, WifiHighIcon, WifiSlashIcon } from "@phosphor-icons/react";

import { fmtDur } from "../format";
import { presence, type PosteEntry } from "../mqtt/fleet";
import { useMqtt } from "../mqtt/MqttProvider";
import { useFleet } from "../mqtt/useFleet";
import { Widget } from "./Widget";

const SUMMARY_TEXT: Record<string, string> = {
  NORMAL: "Tudo em ordem",
  ALERTS: "Com alertas",
  SAFE_MODE: "Modo seguro",
};

function summaryOf(p: PosteEntry): string | null {
  const summary = (p.status as { summary?: unknown } | null)?.summary;
  return typeof summary === "string" ? SUMMARY_TEXT[summary] ?? null : null;
}

function PosteCard({ poste, now, openedAt }: { poste: PosteEntry; now: number; openedAt: number }) {
  const link = presence(poste, now, openedAt);
  const online = link === "online";
  const summary = summaryOf(poste);
  return (
    <a className={`poste-card${online ? " is-online" : ""}`} href={`?poste=${encodeURIComponent(poste.id)}`}>
      <span className="poste-name"><LampIcon weight="fill" aria-hidden="true" /> {poste.id}</span>
      <span className="poste-link">
        {online ? <WifiHighIcon weight="bold" aria-hidden="true" /> : <WifiSlashIcon weight="bold" aria-hidden="true" />}
        {online ? "Conectado" : link === "checking" ? "Verificando..." : "Sem comunicação"}
      </span>
      <span className="poste-meta">
        {poste.lastLiveAt === null ? "Sem contato nesta sessão" : `Visto há ${fmtDur(now - poste.lastLiveAt)}`}
        {summary && online ? ` · ${summary}` : ""}
      </span>
    </a>
  );
}

// Tela inicial do hub: todos os postes que já falaram com o broker
export function PostesView() {
  const { postes, now, openedAt } = useFleet();
  const { username, logout, status } = useMqtt();
  return (
    <main className="postes-screen">
      <Widget
        color="#1f8fd6"
        icon={LampIcon}
        title="Postes"
        waves={false}
        aside={
          <button type="button" className="btn btn-glass" onClick={logout}>
            <SignOutIcon weight="bold" aria-hidden="true" /> Sair{username ? ` (${username})` : ""}
          </button>
        }
      >
        {status === "connecting" && <p className="widget-note">Reconectando ao broker...</p>}
        {postes.length === 0 ? (
          <p className="widget-note">Nenhum poste conectado ainda. Ligue um ESP32 numa das redes do CESAR.</p>
        ) : (
          <div className="postes-grid">
            {postes.map((p) => <PosteCard key={p.id} poste={p} now={now} openedAt={openedAt} />)}
          </div>
        )}
      </Widget>
    </main>
  );
}
