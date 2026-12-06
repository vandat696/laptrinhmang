/* Bo quan PNG trong res/pieces, dung chung cho ban thu va preview. */
(function () {
  "use strict";
  const files = {
    p: "pawn",
    r: "rook",
    n: "knight",
    b: "bishop",
    q: "queen",
    k: "king",
  };
  const names = { p: "Tốt", r: "Xe", n: "Mã", b: "Tượng", q: "Hậu", k: "Vua" };
  // Resolve against this script so the preview also works when opened as a local file.
  const base = new URL("../res/pieces/", document.currentScript.src).href;
  window.ChessPieces = {
    label: function (piece) {
      return (
        names[piece.toLowerCase()] +
        (piece === piece.toUpperCase() ? " Trắng" : " Đen")
      );
    },
    render: function (piece) {
      if (!piece || !files[piece.toLowerCase()]) return "";
      const side = piece === piece.toUpperCase() ? "white" : "black";
      return (
        '<img class="chess-piece" src="' +
        base +
        side +
        "/" +
        side +
        "-" +
        files[piece.toLowerCase()] +
        '.png" width="128" height="128" alt="" aria-hidden="true" draggable="false">'
      );
    },
  };
})();
