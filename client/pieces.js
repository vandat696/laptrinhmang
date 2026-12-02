/* SVG goc tu ve: khong phu thuoc font, CDN hoac emoji. */
(function () {
  "use strict";
  const shapes = {
    p: '<circle cx="50" cy="24" r="11"/><path d="M40 38h20c-3 14-2 23 8 32H32c10-9 11-18 8-32Z"/><path d="M30 71h40l5 11H25Z"/>',
    r: '<path d="M26 15h12v12h7V15h10v12h7V15h12v25H26Z"/><path d="M33 41h34l-4 27H37Z"/><path d="M31 69h38l6 13H25Z"/><path d="M34 34h32" fill="none"/>',
    n: '<path d="M29 70c-1-16 6-29 20-35l-15 2-10-8 17-12 7-10 7 12c16 3 23 15 20 30-2 9-8 16-7 21Z"/><path d="M31 71h39l6 11H25Z"/><path d="m36 29 6 2M53 21c-4 7-3 12 2 15" fill="none"/><circle cx="48" cy="25" r="2.5" stroke="none" class="piece-detail"/>',
    b: '<path d="M50 10C40 22 29 30 32 41c2 7 9 11 18 11s16-4 18-11C71 30 60 22 50 10Z"/><path d="m54 22-10 17" fill="none"/><path d="M40 54h20l7 16H33Z"/><path d="M29 71h42l5 11H24Z"/>',
    q: '<path d="m26 27 13 12 11-19 11 19 13-12-9 36H35Z"/><circle cx="25" cy="22" r="5"/><circle cx="50" cy="13" r="5"/><circle cx="75" cy="22" r="5"/><path d="M34 64h32l5 8H29Z"/><path d="M29 73h42l5 9H24Z"/><path d="M38 52h24" fill="none"/>',
    k: '<path d="M46 8h8v8h8v7h-8v10h-8V23h-8v-7h8Z"/><path d="M50 36c-15-14-29-2-23 12l9 16h28l9-16c6-14-8-26-23-12Z"/><path d="M36 65h28l6 8H30Z"/><path d="M29 74h42l5 8H24Z"/><path d="M50 38v20" fill="none"/>'
  };
  const names = {p:"Tốt",r:"Xe",n:"Mã",b:"Tượng",q:"Hậu",k:"Vua"};
  window.ChessPieces = {
    label: function (piece) { return names[piece.toLowerCase()] + (piece === piece.toUpperCase() ? " Trắng" : " Đen"); },
    render: function (piece) {
      if (!piece || !shapes[piece.toLowerCase()]) return "";
      const white = piece === piece.toUpperCase();
      const fill = white ? "#fffdf5" : "#23313a";
      const stroke = white ? "#25363b" : "#e1e8e6";
      return '<svg class="chess-piece" viewBox="0 0 100 100" aria-hidden="true" focusable="false" xmlns="http://www.w3.org/2000/svg"><g fill="' + fill + '" stroke="' + stroke + '" stroke-width="3.2" stroke-linejoin="round" stroke-linecap="round" style="--detail:' + (white ? "#25363b" : "#fffdf5") + '">' + shapes[piece.toLowerCase()] + '</g></svg>';
    }
  };
})();
