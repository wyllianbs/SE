#pragma once

#include <QColor>
#include <QPointer>
#include <QWidget>

class QComboBox;
class QLineEdit;
class QCheckBox;
class QLabel;
class QPushButton;
class QTextEdit;

/** Barra de busca e substituição, exibida sob as abas (estilo Kate). */
class FindBar : public QWidget
{
    Q_OBJECT
public:
    explicit FindBar(QWidget *parent = nullptr);

    void setEditor(QTextEdit *editor);
    /** Abre a barra (ou, se já aberta, só devolve o foco ao campo de busca).
     *  Não alterna: fecha só com Esc ou com o botão ✕. */
    void activate(bool replace);
    /** Recolore os ícones das setas conforme o tema; `accent` destaca o aviso de
     *  "a busca deu a volta" no status. */
    void setIconColor(const QColor &color, const QColor &accent = QColor());

    void findNext();
    void findPrevious();

protected:
    void keyPressEvent(QKeyEvent *event) override;

private:
    bool find(bool backward);
    /** Aviso flutuante discreto no canto inferior direito do editor (como no
     *  Kate): ícone + texto, some sozinho. Usado para "deu a volta", "não
     *  encontrado" e substituições. */
    void showOverlay(const QString &text, char32_t glyph);
    void hideOverlay();
    void replaceOne();
    void replaceAll();
    QString pattern() const;
    void addToHistory(const QString &text);
    void loadHistory();
    void saveHistory();

    QTextEdit *m_editor = nullptr;
    QComboBox *m_find;          //< combo editável com histórico de buscas
    QLineEdit *m_replace;
    QWidget *m_replaceRow;
    QCheckBox *m_caseSensitive;
    QCheckBox *m_wholeWord;
    QPointer<QWidget> m_overlay;      //< aviso flutuante (filho do editor atual)
    QLabel *m_overlayIcon = nullptr;
    QLabel *m_overlayText = nullptr;
    class QTimer *m_overlayTimer;
    QPushButton *m_prev;
    QPushButton *m_next;
    QColor m_iconColor;
    QColor m_accent; //< cor do aviso flutuante (acento do tema)
};
