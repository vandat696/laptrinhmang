/* Trang tu choi: C la noi quyet dinh tinh hop le; JS chi ve va gui thao tac. */
(function () {
  "use strict";
  const $ = function (id) { return document.getElementById(id); };
  const state = {scenario:"initial", moves:[], data:null, selected:null, flipped:false, busy:false};
  let pendingPromotion = null;
  const hints = {
    initial:"Bắt đầu một ván mới. Đi lần lượt Trắng rồi Đen; hoàn tác để thử một hướng khác.",
    castle:"Trắng đi e1g1 hoặc e1c1 để nhập thành. Sau đó thử nhập thành cho Đen.",
    enpassant:"Đen vừa đi d7d5. Trắng có thể bắt qua đường bằng e5d6, chỉ trong lượt này.",
    promotion:"Đưa tốt a7 lên a8 và chọn Hậu, Xe, Tượng hoặc Mã.",
    pin:"Xe Trắng e2 đang che vua e1. Thử e2f2: nước này phải bị từ chối vì làm lộ vua.",
    mate:"Trắng có thể kết thúc bằng g6g7. Sau đó dùng Hoàn tác để thử nước khác.",
    stalemate:"Đen không có nước hợp lệ nhưng không bị chiếu: ván hòa ngay từ thế bắt đầu.",
    seventyfive:"Đã có 149 nửa nước không đi tốt hay bắt quân. Thử a1a2 để chạm giới hạn 75 nước mỗi bên."
  };
  const statuses = ["Ván đang diễn ra","Vua đang bị chiếu","Trắng chiếu hết — Trắng thắng","Đen chiếu hết — Đen thắng","Hòa: hết nước đi, không bị chiếu","Hòa: không đủ vật chất chiếu hết","Hòa: giới hạn 75 nước"];
  function squareName(i) { return "abcdefgh"[i%8] + (Math.floor(i/8)+1); }
  function sideOf(piece) { return piece === "." ? 0 : piece === piece.toUpperCase() ? 1 : -1; }
  function feedback(text, kind) { $("feedback").textContent = text; $("feedback").className = "feedback " + (kind || ""); }
  function setBusy(value) {
    state.busy = value;
    $("board").setAttribute("aria-busy",String(value));
    $("undo").disabled = value || !state.moves.length;
    $("reset").disabled = $("scenario").disabled = $("move-submit").disabled = value;
  }
  function renderBoard() {
    const data = state.data;
    $("board").replaceChildren();
    if (!data) return;
    const selectedName = state.selected === null ? "" : squareName(state.selected);
    const targets = new Set(data.legal.filter(function (m) { return m.slice(0,2) === selectedName; }).map(function (m) { return m.slice(2,4); }));
    const last = state.moves[state.moves.length-1] || "";
    for (let row = 0; row < 8; row++) {
      for (let col = 0; col < 8; col++) {
        const rank = state.flipped ? row : 7-row;
        const file = state.flipped ? 7-col : col;
        const i = rank*8+file;
        const name = squareName(i);
        const piece = data.board[i];
        const cell = document.createElement("button");
        cell.type = "button"; cell.dataset.square = name; cell.id = "sq-" + name;
        cell.className = "square" + ((rank+file)%2 === 0 ? " dark" : "") +
          (i === state.selected ? " selected" : "") +
          ((last.slice(0,2) === name || last.slice(2,4) === name) ? " last" : "") +
          (data.checkSquare === i ? " in-check" : "") +
          (targets.has(name) && $("show-legal").checked ? " legal" : "") +
          (piece !== "." ? " has-piece" : "");
        cell.setAttribute("aria-label",name + ": " + (piece === "." ? "ô trống" : ChessPieces.label(piece)));
        cell.setAttribute("aria-pressed",String(state.selected === i));
        if (piece !== ".") cell.innerHTML = ChessPieces.render(piece);
        if (col === 0) { const label = document.createElement("span"); label.className="coord rank"; label.textContent=rank+1; cell.appendChild(label); }
        if (row === 7) { const label = document.createElement("span"); label.className="coord file"; label.textContent="abcdefgh"[file]; cell.appendChild(label); }
        cell.addEventListener("click",function () { clickSquare(i); });
        cell.addEventListener("keydown",function (event) {
          const delta = {ArrowLeft:-1,ArrowRight:1,ArrowUp:-8,ArrowDown:8}[event.key];
          if (delta) { event.preventDefault(); const cells=Array.from($("board").children); const next=cells.indexOf(cell)+delta; if(cells[next]) cells[next].focus(); }
        });
        $("board").appendChild(cell);
      }
    }
  }
  function render() {
    const data = state.data;
    if (!data) return;
    renderBoard();
    $("turn-label").replaceChildren();
    const disc=document.createElement("span"); disc.className="turn-disc"+(data.turn===-1?" black":""); disc.setAttribute("aria-hidden","true");
    $("turn-label").append(disc,document.createTextNode(data.status>=2?"Ván đã kết thúc":data.turn===1?"Lượt Trắng":"Lượt Đen"));
    $("position-status").textContent = statuses[data.status] || "Trạng thái chưa xác định";
    $("scenario-hint").textContent = hints[state.scenario];
    $("move-count").textContent = state.moves.length + " nửa nước";
    $("history").replaceChildren();
    if (!state.moves.length) {
      const item=document.createElement("li"); item.className="empty"; item.textContent="Chưa có nước đi."; $("history").appendChild(item);
    } else state.moves.forEach(function (move,index) {
      const item=document.createElement("li");
      const side=data.startTurn * (index%2?-1:1);
      const sideLabel=document.createElement("span"); sideLabel.className="move-side"; sideLabel.textContent=(index+1)+". "+(side===1?"Trắng":"Đen");
      const notation=document.createElement("span"); notation.className="move-notation"; notation.textContent=move.slice(0,2)+" → "+move.slice(2,4)+(move[4]?" = "+move[4].toUpperCase():"");
      item.append(sideLabel,notation); $("history").appendChild(item);
    });
    $("history").scrollTop=$("history").scrollHeight;
  }
  async function request(moves, label) {
    if (state.busy) return;
    setBusy(true);
    try {
      const response=await fetch("/api/state?scenario="+state.scenario+"&moves="+moves.join(","),{cache:"no-store"});
      if (!response.ok) throw new Error("HTTP "+response.status);
      const data=await response.json();
      if (!data.board || !Array.isArray(data.legal)) throw new Error("Dữ liệu không hợp lệ");
      state.data=data; state.moves=moves.slice(0,data.played); state.selected=null;
      render();
      if (!data.valid) {
        feedback(data.error==="GAME_OVER"?"Ván đã kết thúc. Hãy hoàn tác hoặc chơi lại thế này.":"Nước "+(moves[data.played]||"")+" không hợp lệ. Bàn cờ được giữ nguyên.","error");
      } else if (data.status>=2) feedback(statuses[data.status]+". Bạn có thể hoàn tác hoặc chọn thế khác.","success");
      else if (data.status===1) feedback("Chiếu! "+(data.turn===1?"Trắng":"Đen")+" phải đưa vua ra khỏi thế bị chiếu.","error");
      else feedback(label || "Chọn một quân của bên đến lượt để bắt đầu.","success");
    } catch (error) {
      feedback("Không kết nối được bộ luật C. Hãy chạy tests/run_chess_lab.ps1 rồi tải lại trang.","error");
      console.error(error);
    } finally { setBusy(false); }
  }
  function makeMove(move) { return request(state.moves.concat(move),"Đã đi "+move+". Đến lượt "+(state.data.turn===1?"Đen":"Trắng")+"."); }
  function clickSquare(i) {
    if (state.busy || !state.data) return;
    if (state.data.status>=2) { feedback("Ván đã kết thúc. Hãy hoàn tác hoặc chọn thế khác."); return; }
    const piece=state.data.board[i];
    if (sideOf(piece)===state.data.turn) {
      state.selected=state.selected===i?null:i; renderBoard();
      if(state.selected!==null) feedback("Đã chọn "+ChessPieces.label(piece)+" ở "+squareName(i)+". Chọn ô đến.");
      const focus=$("sq-"+squareName(i)); if(focus) focus.focus();
      return;
    }
    if (state.selected===null) { feedback("Hãy chọn một quân "+(state.data.turn===1?"Trắng":"Đen")+" trước."); return; }
    const move=squareName(state.selected)+squareName(i);
    const options=state.data.legal.filter(function (m) { return m.slice(0,4)===move && m.length===5; });
    if(options.length) { choosePromotion(move,options); return; }
    makeMove(move);
  }
  function choosePromotion(move,options) {
    pendingPromotion=move;
    $("promotion-options").replaceChildren();
    const names={q:"Hậu",r:"Xe",b:"Tượng",n:"Mã"};
    options.forEach(function (m) {
      const type=m[4]; const button=document.createElement("button");
      button.type="button"; button.className="promotion-option"; button.setAttribute("aria-label","Phong "+names[type]);
      button.innerHTML=ChessPieces.render(state.data.turn===1?type.toUpperCase():type);
      const label=document.createElement("span"); label.textContent=names[type]; button.appendChild(label);
      button.addEventListener("click",function () { const chosen=pendingPromotion+type; pendingPromotion=null; $("promotion-dialog").close(); makeMove(chosen); });
      $("promotion-options").appendChild(button);
    });
    $("promotion-dialog").showModal();
  }
  $("move-form").addEventListener("submit",function (event) {
    event.preventDefault();
    const move=$("move-input").value.trim().toLowerCase();
    if(!/^[a-h][1-8][a-h][1-8][qrbn]?$/.test(move)) { feedback("Nhập đúng dạng e2e4, hoặc a7a8q khi phong cấp.","error"); return; }
    if(!state.data || state.busy) return;
    if(move.length===4) {
      const options=state.data.legal.filter(function (m) { return m.slice(0,4)===move && m.length===5; });
      if(options.length) { choosePromotion(move,options); return; }
    }
    makeMove(move); $("move-input").value="";
  });
  $("promotion-cancel").addEventListener("click",function () { pendingPromotion=null; $("promotion-dialog").close(); });
  $("promotion-dialog").addEventListener("cancel",function () { pendingPromotion=null; });
  $("undo").addEventListener("click",function () { request(state.moves.slice(0,-1),"Đã hoàn tác một nước. Bạn có thể thử nước khác."); });
  $("reset").addEventListener("click",function () { request([],"Đã đặt lại thế cờ."); });
  $("scenario").addEventListener("change",function () { state.scenario=$("scenario").value; request([]); });
  $("flip").addEventListener("click",function () { state.flipped=!state.flipped; renderBoard(); });
  $("show-legal").addEventListener("change",renderBoard);
  $("brand-piece").innerHTML=ChessPieces.render("N");
  request([]);
})();
