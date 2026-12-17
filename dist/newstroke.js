// Newstroke Latin glyphs by Vladimir Uryvaev (CC0).
// https://gitlab.com/kicad/code/kicad/-/tree/ecba8b5578dc0677d01f8f457d04d4e368140e5a/helpers/tools_to_build_newstroke-font
const glyphs = {
  "0": "H\\QFSFUGVHWJXNXSWWVYUZS[Q[OZNYMWLSLNMJNHOGQF",
  "1": "H\\X[L[ RR[RFPINKLL",
  "2": "H\\LHMGOFTFVGWHXJXLWOK[X[",
  "3": "H\\KFXFQNTNVOWPXRXWWYVZT[N[LZKY",
  "4": "H\\VMV[ RQELTYT",
  "5": "H\\WFMFLPMOONTNVOWPXRXWWYVZT[O[MZLY",
  "6": "H\\VFRFPGOHMKLOLWMYNZP[T[VZWYXWXRWPVOTNPNNOMPLR",
  "7": "H\\KFYFP[",
  "8": "H\\PONNMMLKLJMHNGPFTFVGWHXJXKWMVNTOPONPMQLSLWMYNZP[T[VZWYXWXSWQVPTO",
  "9": "H\\N[R[TZUYWVXRXJWHVGTFPFNGMHLJLOMQNRPSTSVRWQXO",
  " ": "JZ",
  "A": "I[MUWU RK[RFY[",
  "B": "G\\SPVQWRXTXWWYVZT[L[LFSFUGVHWJWLVNUOSPLP",
  "C": "F[WYVZS[Q[NZLXKVJRJOKKLINGQFSFVGWH",
  "D": "G\\L[LFQFTGVIWKXOXRWVVXTZQ[L[",
  "E": "H[MPTP RW[M[MFWF",
  "F": "HZTPMP RM[MFWF",
  "G": "F[VGTFQFNGLIKKJOJRKVLXNZQ[S[VZWYWRSR",
  "H": "G]L[LF RLPXP RX[XF",
  "I": "MWR[RF",
  "J": "JZUFUUTXRZO[M[",
  "K": "G\\L[LF RX[OO RXFLR",
  "L": "HYW[M[MF",
  "M": "F^K[KFRUYFY[",
  "N": "G]L[LFX[XF",
  "O": "G]PFTFVGXIYMYTXXVZT[P[NZLXKTKMLINGPF",
  "P": "G\\L[LFTFVGWHXJXMWOVPTQLQ",
  "Q": "G]Z]X\\VZSWQVOV RP[NZLXKTKMLINGPFTFVGXIYMYTXXVZT[P[",
  "R": "G\\X[QQ RL[LFTFVGWHXJXMWOVPTQLQ",
  "S": "H\\LZO[T[VZWYXWXUWSVRTQPPNOMNLLLJMHNGPFUFXG",
  "T": "JZLFXF RR[RF",
  "U": "G]LFLWMYNZP[T[VZWYXWXF",
  "V": "I[KFR[YF",
  "W": "F^IFN[RLV[[F",
  "X": "H\\KFY[ RYFK[",
  "Y": "I[RQR[ RKFRQYF",
  "Z": "H\\KFYFK[Y[",
  ".": "MWRYSZR[QZRYR[",
  "-": "E_JSZS",
  "+": "E_JSZS RR[RK",
  "/": "G][EI`",
  "·": "JZRRQSRTSSRRRT",
  "Ø": "E_LMXY RXMLY"
};

export function drawLegend(svg, {x, y, text, size=14, anchor='middle', style=''}) {
  const unit = size / 21;
  const chars = Array.from(text.toUpperCase(), char => glyphs[char === '−' ? '-' : char] || glyphs[' ']);
  const width = chars.reduce((sum, code) => sum + code.charCodeAt(1) - code.charCodeAt(0), 0);
  let left = 0;
  let path = '';
  for (const code of chars) {
    const bearing = code.charCodeAt(0);
    let pen = 'M';
    for (let index = 2; index < code.length; index += 2) {
      if (code.slice(index,index+2) === ' R') { pen = 'M'; continue; }
      path += pen + (left + code.charCodeAt(index) - bearing) + ' ' + (code.charCodeAt(index+1) - 91);
      pen = 'L';
    }
    left += code.charCodeAt(1) - bearing;
  }
  const node = document.createElementNS('http://www.w3.org/2000/svg','path');
  node.setAttribute('d', path);
  node.setAttribute('transform', `translate(${x - width * unit * ({middle:.5,end:1}[anchor] || 0)} ${y}) scale(${unit})`);
  node.setAttribute('class','legend '+style);
  svg.append(node);
  return node;
}
