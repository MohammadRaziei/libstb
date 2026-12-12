import React from 'react';
import useBaseUrl from '@docusaurus/useBaseUrl';
import styles from './Grid.module.css';

// A picture in a cell, written ![what it shows](img/examples/topic/name.png): the path is under static/, as for Compare.
function CellPicture({alt, src}: {alt: string; src: string}): React.ReactElement {
  return <img className={styles.picture} src={useBaseUrl(src)} alt={alt} loading="lazy" />;
}

// A table with a header row and any number of columns: the cells may hold `inline code`, written with backticks, [links] and pictures.
// The look is the one of the "API at a glance" table (Differ), without the language tabs.
function cell(text: string): React.ReactNode {
  // `code`, ![picture](path) and [text](link) are the only marks a cell may hold.
  return text.split(/(`[^`]*`|!\[[^\]]*\]\([^)]*\)|\[[^\]]*\]\([^)]*\))/).map((part, i) => {
    const picture = /^!\[([^\]]*)\]\(([^)]*)\)$/.exec(part);
    if (picture) return <CellPicture key={i} alt={picture[1]} src={picture[2]} />;
    if (part.startsWith('`')) {
      // Words of a code piece stay whole; the piece may break between its words.
      const words = part.slice(1, -1).split(' ');
      return (
        <code key={i}>
          {words.map((w, k) => (
            <React.Fragment key={k}>
              {k ? ' ' : null}
              <span className={styles.word}>{w}</span>
            </React.Fragment>
          ))}
        </code>
      );
    }
    const link = /^\[([^\]]*)\]\(([^)]*)\)$/.exec(part);
    return link ? <a key={i} href={link[2]}>{link[1]}</a> : <React.Fragment key={i}>{part}</React.Fragment>;
  });
}

export default function Grid({head, rows}: {head: string[]; rows: string[][]}) {
  return (
    <div className={styles.wrap}>
      <table className={styles.table}>
        <thead>
          <tr>
            {head.map((h) => (
              <th key={h} scope="col">
                {cell(h)}
              </th>
            ))}
          </tr>
        </thead>
        <tbody>
          {rows.map((row) => (
            <tr key={row.join('|')}>
              {row.map((text, i) =>
                i === 0 ? (
                  <th key={i} scope="row" className={styles.what}>
                    {cell(text)}
                  </th>
                ) : (
                  <td key={i}>{cell(text)}</td>
                ),
              )}
            </tr>
          ))}
        </tbody>
      </table>
    </div>
  );
}
