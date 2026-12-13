#include "lyricwidget.h"
#include <QPainter>
#include <QFontMetrics>
#include "debug.h"
#include <QThread>
#include <QPainterPath>
#include <algorithm>

LyricWidget::LyricWidget(QWidget *parent)
    : QWidget(parent)
{

}

LyricWidget::~LyricWidget()
{
    if (this->autoTickTimer)
    {
        disconnect(this->autoTickTimer);
        this->autoTickTimer->stop();
        this->autoTickTimer->deleteLater();
    }
}

void LyricWidget::setText(const QString &text, int64_t pmills)
{
    originText = text;
    offset = 0;
    front = true;
    DEBUG("Set Origin Lyric Text: " << text);

    // Clean spaces and spaces around newlines.
    QString tempText;
    tempText.reserve(text.size());
    bool pendingSpace = false;
    for (const QChar ch : text)
    {
        if (ch == QLatin1Char(' '))
        {
            if (!tempText.isEmpty() &&
                !tempText.endsWith(QLatin1Char('\n')) &&
                !tempText.endsWith(QLatin1Char('\r')))
            {
                pendingSpace = true;
            }

            continue;
        }

        if (ch == QLatin1Char('\n') || ch == QLatin1Char('\r'))
        {
            pendingSpace = false;
            tempText.append(ch);
            continue;
        }

        if (pendingSpace)
        {
            tempText.append(QLatin1Char(' '));
            pendingSpace = false;
        }

        tempText.append(ch);
    }
    DEBUG("Set Lyric Text: " << tempText);

    // Align text.
    const QFontMetrics fm(font);
    const QStringList lines = tempText.split(QLatin1Char('\n'));
    int maxLength = 0;
    for (const QString &line : lines)
    {
        maxLength = std::max(maxLength, fm.horizontalAdvance(line));
    }

    maxWidth = maxLength;
    originText = lines.isEmpty() ? "" : lines.join(QLatin1Char('\n'));
    const int widgetWidth = width();
    needScroll = maxWidth > widgetWidth;
    speed = maxWidth * 1.0 / widgetWidth * 16;
    offset = -speed;

    if (pmills != -1 && this->autoTickTimer)
    {
        const double dis = maxWidth - widgetWidth - 4 * offset;
        const double targetTime = std::max(pmills * 0.8 / 1000.0, 1000.0);
        speed = dis / targetTime;
        offset = -speed;
    }

    DEBUG(
        "Width " << widgetWidth
        << " Need Scroll: " << needScroll
        << " Speed: " << speed
        << " Offset: " << offset
    );

    DEBUG(originText);
    update();
}

void LyricWidget::setSpeed(const double speed)
{
    this->speed = speed;
}

void LyricWidget::setColor(const QString &color)
{
    this->color = QColor(color);
}

void LyricWidget::setOutlineColor(const QString& color)
{
    this->outlineColor = QColor(color);
}

void LyricWidget::setOutlineWidth(const int width)
{
    this->outlineWidth = width;
}

void LyricWidget::enableAutoTick(int64_t period)
{
    if (this->autoTickTimer != nullptr) return;
    this->autoTickTimer = new QTimer(this);
    this->autoTickPeriod = period;

    connect(this->autoTickTimer, &QTimer::timeout, this, &LyricWidget::doTick);

    this->autoTickTimer->setInterval(period);
    this->autoTickTimer->start();
}

void LyricWidget::pauseAutoTick(bool flag)
{
    if (this->autoTickTimer == nullptr) return;
    if (flag)
    {
        this->autoTickTimer->stop();
    }
    else
    {
        this->autoTickTimer->start();
    }
}

void LyricWidget::lockFontSize(bool flag)
{
    this->fontSizeLock = flag;
}

void LyricWidget::doTick()
{
    if (!needScroll)
    {
        return;
    }
    if (front)
    {
        if (maxWidth - offset < width())
        {
            front = false;
        }
    } else {
        if (offset <= 0)
        {
            front = true;
        }
    }
    const auto distance = (front ? speed : -speed) * (this->autoTickTimer ? this->autoTickTimer->interval() : 1);
    if (distance != 0)
    {
        offset = offset + distance;
        update();
    }
}

void LyricWidget::tick()
{
    if (nullptr != autoTickTimer) return;
    doTick();
}

void LyricWidget::paintEvent(QPaintEvent *event)
{

    QPainter painter(this);
    painter.setFont(font);

#   ifdef DEBUG_FLAG
    painter.setPen(QColor::fromRgb(0, 0, 0, 255));
    painter.drawRect(0, 0, width(), height());
    painter.setPen(QColor::fromRgb(255, 255, 255, 255));
    painter.drawRect(-offset, 0, width() + offset, height());
#   endif
    painter.setPen(color);

    QFontMetrics fm(font);
    QStringList lines = originText.split("\n");
    int lineRawHeight = height() / lines.size();
    int lineHeight = lineRawHeight * 0.8;
    int idx = 0;
    int currentOffset = offset, currentWidth = width();
    for (auto begin = lines.cbegin(), end = lines.cend(); begin != end; ++begin)
    {
        int w = fm.boundingRect(*begin).width();
        int x = (currentWidth - w) >> 1;
        int y = idx * lineRawHeight;

        painter.save();
        if (needScroll)
        {
            QRect rect = QRect(-offset, y, width() + offset, lineHeight);
            drawText(painter, rect, font, *begin, color, outlineColor);
        } else
        {
            QRect rect = QRect(0, y, currentWidth, lineHeight);
            drawText(painter, rect, font, *begin, color, outlineColor);
        }

        painter.restore();
        ++idx;
    }
}

void LyricWidget::drawText(QPainter& painter, const QRect& rect, const QFont& font, const QString& text, const QColor& fontColor, const QColor& outlineColor)
{
    QFontMetrics fm(font);
    QRect textRect = fm.boundingRect(text);
    QString str = text;
    int strLen = fm.horizontalAdvance(str);
    int startX = rect.x() >= 0 ? rect.x() : 0;
    QRect absRect(startX, rect.y(), rect.right() - startX, rect.height());
    QTransform offset;
    // 宽度布满矩形情况
    if (absRect.width() < strLen)
    {
        int len = fm.horizontalAdvance(str);
        offset.translate(rect.x(), 0);
    }
    // 宽度没有布满，居中放置
    else {
        absRect.setX(absRect.x() + ((absRect.width() - strLen) >> 1));
    }

    QPainterPath path;
    path.addText(absRect.x(), absRect.bottom(), font, str);

    QPen pen;
    pen.setWidth(outlineWidth);
    pen.setColor(outlineColor);
    pen.setStyle(Qt::PenStyle::SolidLine);

    painter.setTransform(offset);
    painter.setRenderHint(QPainter::RenderHint::Antialiasing);
    painter.setRenderHint(QPainter::RenderHint::TextAntialiasing);
    painter.setRenderHint(QPainter::RenderHint::SmoothPixmapTransform);
    painter.strokePath(path, pen);
    painter.fillPath(path, QBrush(fontColor));

}

void LyricWidget::resizeEvent(QResizeEvent *event)
{
    if (this->fontSizeLock)
    {
        return;
    }
    int size = (event->size().height() / 2.5);
    font.setPixelSize(size);
}

QFont LyricWidget::getFont() const
{
    return font;
}

void LyricWidget::setFont(const QFont &newFont)
{
    font = newFont;
}
