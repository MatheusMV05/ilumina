// Poste aberto no painel: ?poste=ID na URL. Sem ele, o hub mostra a lista de postes.
export const POSTE_ID = new URLSearchParams(location.search).get("poste");
