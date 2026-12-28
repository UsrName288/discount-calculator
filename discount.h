// discount.h - классы предметной области и расчёта скидок
#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <iomanip>
#include <memory>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace shop {

// Деньги хранятся целым числом тиын (1 тенге = 100 тиын), чтобы избежать
// ошибок округления, свойственных типам float и double.
using Money = std::int64_t;

// Процент хранится в базисных пунктах: 1% = 100, 7,5% = 750.
// Результат округляется до целого тиына "половина вверх".
inline Money percentOf(Money base, int basisPoints) {
    return (base * basisPoints + 5000) / 10000;
}

inline std::string formatPercent(int basisPoints) {
    std::ostringstream out;
    out << basisPoints / 100;
    if (basisPoints % 100 != 0) {
        out << ',' << std::setw(2) << std::setfill('0') << basisPoints % 100;
    }
    out << '%';
    return out.str();
}

inline std::string formatMoney(Money value) {
    const bool negative = value < 0;
    if (negative) value = -value;
    const std::string whole = std::to_string(value / 100);
    std::string grouped;
    int count = 0;
    for (auto it = whole.rbegin(); it != whole.rend(); ++it, ++count) {
        if (count > 0 && count % 3 == 0) grouped.push_back(' ');
        grouped.push_back(*it);
    }
    std::reverse(grouped.begin(), grouped.end());
    std::ostringstream out;
    out << (negative ? "-" : "") << grouped << ',' << std::setw(2)
        << std::setfill('0') << value % 100 << " \xE2\x82\xB8";  // знак тенге
    return out.str();
}

// Длина строки в символах UTF-8 (для выравнивания кириллицы в таблицах).
inline std::size_t utf8Length(const std::string& text) {
    std::size_t count = 0;
    for (unsigned char c : text) {
        if ((c & 0xC0) != 0x80) ++count;
    }
    return count;
}
inline std::string padRight(const std::string& text, std::size_t width) {
    const std::size_t len = utf8Length(text);
    return len >= width ? text : text + std::string(width - len, ' ');
}
inline std::string padLeft(const std::string& text, std::size_t width) {
    const std::size_t len = utf8Length(text);
    return len >= width ? text : std::string(width - len, ' ') + text;
}

// ---------------------------------------------------------------- Товар
class Product {
public:
    Product(int id, std::string name, std::string category, Money price)
        : id_(id), name_(std::move(name)), category_(std::move(category)),
          price_(price) {
        if (price_ < 0) throw std::invalid_argument("Цена не может быть отрицательной");
    }
    int id() const { return id_; }
    const std::string& name() const { return name_; }
    const std::string& category() const { return category_; }
    Money price() const { return price_; }

private:
    int id_;
    std::string name_;
    std::string category_;
    Money price_;
};

struct CartLine {
    Product product;
    int quantity;
    Money gross() const { return product.price() * quantity; }
};

// -------------------------------------------------------------- Корзина
class Cart {
public:
    void add(const Product& product, int quantity) {
        if (quantity <= 0) throw std::invalid_argument("Количество должно быть положительным");
        for (auto& line : lines_) {
            if (line.product.id() == product.id()) {
                line.quantity += quantity;
                return;
            }
        }
        lines_.push_back({product, quantity});
    }

    void remove(int productId, int quantity) {
        if (quantity <= 0) throw std::invalid_argument("Количество должно быть положительным");
        auto it = std::find_if(lines_.begin(), lines_.end(), [&](const CartLine& l) {
            return l.product.id() == productId;
        });
        if (it == lines_.end()) throw std::out_of_range("Товара нет в корзине");
        if (quantity > it->quantity) {
            throw std::invalid_argument("Нельзя удалить больше, чем лежит в корзине");
        }
        it->quantity -= quantity;
        if (it->quantity == 0) lines_.erase(it);
    }

    void setPromoCode(const std::string& code) {
        promo_.clear();
        for (unsigned char c : code) promo_.push_back(static_cast<char>(std::toupper(c)));
    }
    const std::string& promoCode() const { return promo_; }
    const std::vector<CartLine>& lines() const { return lines_; }
    bool empty() const { return lines_.empty(); }

private:
    std::vector<CartLine> lines_;
    std::string promo_;
};

// ------------------------------------------- Скидки на позицию (абстракция)
class LineDiscount {
public:
    virtual ~LineDiscount() = default;
    // Размер скидки на позицию; 0, если правило не применимо.
    virtual Money amount(const CartLine& line) const = 0;
    virtual std::string name() const = 0;
};

// Процент от стоимости позиции для товаров заданной категории.
class CategoryDiscount final : public LineDiscount {
public:
    CategoryDiscount(std::string category, int basisPoints)
        : category_(std::move(category)), bp_(basisPoints) {}
    Money amount(const CartLine& line) const override {
        return line.product.category() == category_ ? percentOf(line.gross(), bp_) : 0;
    }
    std::string name() const override {
        return "Скидка " + formatPercent(bp_) + " на \xC2\xAB" + category_ + "\xC2\xBB";
    }

private:
    std::string category_;
    int bp_;
};

// Оптовая скидка: процент при покупке не менее minQuantity единиц.
class QuantityDiscount final : public LineDiscount {
public:
    QuantityDiscount(int minQuantity, int basisPoints)
        : minQuantity_(minQuantity), bp_(basisPoints) {}
    Money amount(const CartLine& line) const override {
        return line.quantity >= minQuantity_ ? percentOf(line.gross(), bp_) : 0;
    }
    std::string name() const override {
        return "Опт от " + std::to_string(minQuantity_) + " шт. -" + formatPercent(bp_);
    }

private:
    int minQuantity_;
    int bp_;
};

// Акция "X по цене Y" для категории: на каждые X единиц (X - Y) бесплатно.
class BuyXPayYDiscount final : public LineDiscount {
public:
    BuyXPayYDiscount(std::string category, int x, int y)
        : category_(std::move(category)), x_(x), y_(y) {
        if (x_ <= 0 || y_ < 0 || y_ >= x_) throw std::invalid_argument("Некорректная акция X по цене Y");
    }
    Money amount(const CartLine& line) const override {
        if (line.product.category() != category_) return 0;
        const int freeUnits = (line.quantity / x_) * (x_ - y_);
        return line.product.price() * freeUnits;
    }
    std::string name() const override {
        return "Акция \xC2\xAB" + std::to_string(x_) + " по цене " + std::to_string(y_) +
               "\xC2\xBB (" + category_ + ")";
    }

private:
    std::string category_;
    int x_;
    int y_;
};

// ------------------------------------------- Скидки на корзину (абстракция)
class CartDiscount {
public:
    virtual ~CartDiscount() = default;
    // base - сумма корзины после скидок на позиции и предыдущих скидок.
    virtual Money amount(const Cart& cart, Money base) const = 0;
    virtual std::string name() const = 0;
};

// Скидка за сумму покупки: если base >= threshold, то процент от base.
class ThresholdDiscount final : public CartDiscount {
public:
    ThresholdDiscount(Money threshold, int basisPoints)
        : threshold_(threshold), bp_(basisPoints) {}
    Money amount(const Cart&, Money base) const override {
        return base >= threshold_ ? percentOf(base, bp_) : 0;
    }
    std::string name() const override {
        return "Покупка от " + formatMoney(threshold_) + " -" + formatPercent(bp_);
    }

private:
    Money threshold_;
    int bp_;
};

// Промокод: процент от base, если код введён в корзине.
class PromoCodeDiscount final : public CartDiscount {
public:
    PromoCodeDiscount(std::string code, int basisPoints)
        : code_(std::move(code)), bp_(basisPoints) {}
    Money amount(const Cart& cart, Money base) const override {
        return cart.promoCode() == code_ ? percentOf(base, bp_) : 0;
    }
    std::string name() const override {
        return "Промокод " + code_ + " -" + formatPercent(bp_);
    }

private:
    std::string code_;
    int bp_;
};

// ------------------------------------------------------------------ Чек
struct ReceiptLine {
    std::string name;
    int quantity;
    Money unitPrice;
    Money gross;
    Money discount;
    std::string discountName;
    Money net() const { return gross - discount; }
};

struct AppliedCartDiscount {
    std::string name;
    Money amount;
};

struct Receipt {
    std::vector<ReceiptLine> lines;
    Money gross = 0;          // сумма без скидок
    Money lineDiscounts = 0;  // сумма скидок на позиции
    std::vector<AppliedCartDiscount> cartDiscounts;
    Money capAdjustment = 0;  // возврат из-за ограничения максимальной скидки
    Money total = 0;          // итого к оплате
    Money totalDiscount() const { return gross - total; }
};

// ------------------------------------------------------ Калькулятор цен
class PriceCalculator {
public:
    explicit PriceCalculator(int maxDiscountBasisPoints = 3000)
        : maxBp_(maxDiscountBasisPoints) {}

    void addLineDiscount(std::unique_ptr<LineDiscount> d) { lineRules_.push_back(std::move(d)); }
    void addCartDiscount(std::unique_ptr<CartDiscount> d) { cartRules_.push_back(std::move(d)); }
    int maxDiscountBasisPoints() const { return maxBp_; }

    Receipt calculate(const Cart& cart) const {
        Receipt r;
        for (const auto& line : cart.lines()) {
            Money best = 0;
            std::string bestName;
            for (const auto& rule : lineRules_) {
                const Money a = std::min(rule->amount(line), line.gross());
                if (a > best) {
                    best = a;
                    bestName = rule->name();
                }
            }
            r.lines.push_back({line.product.name(), line.quantity, line.product.price(),
                               line.gross(), best, bestName});
            r.gross += line.gross();
            r.lineDiscounts += best;
        }

        Money base = r.gross - r.lineDiscounts;
        for (const auto& rule : cartRules_) {
            const Money a = rule->amount(cart, base);
            if (a > 0) {
                r.cartDiscounts.push_back({rule->name(), a});
                base -= a;
            }
        }

        const Money maxDiscount = percentOf(r.gross, maxBp_);
        const Money totalDiscount = r.gross - base;
        if (totalDiscount > maxDiscount) {
            r.capAdjustment = totalDiscount - maxDiscount;
            base = r.gross - maxDiscount;
        }
        r.total = base;
        return r;
    }

private:
    int maxBp_;
    std::vector<std::unique_ptr<LineDiscount>> lineRules_;
    std::vector<std::unique_ptr<CartDiscount>> cartRules_;
};

// ------------------------------------------------------------ Вывод чека
inline void printReceipt(std::ostream& out, const Receipt& r) {
    const std::string line(91, '-');
    out << line << '\n'
        << padRight("Наименование", 26) << padLeft("Кол.", 5) << padLeft("Цена", 15)
        << padLeft("Сумма", 15) << padLeft("Скидка", 15) << padLeft("К оплате", 15) << '\n'
        << line << '\n';
    for (const auto& l : r.lines) {
        out << padRight(l.name, 26) << padLeft(std::to_string(l.quantity), 5)
            << padLeft(formatMoney(l.unitPrice), 15) << padLeft(formatMoney(l.gross), 15)
            << padLeft(l.discount > 0 ? "-" + formatMoney(l.discount) : "-", 15)
            << padLeft(formatMoney(l.net()), 15) << '\n';
        if (l.discount > 0) out << "   > " << l.discountName << '\n';
    }
    out << line << '\n'
        << "Сумма без скидок:               " << formatMoney(r.gross) << '\n'
        << "Скидки на позиции:              -" << formatMoney(r.lineDiscounts) << '\n';
    for (const auto& d : r.cartDiscounts) {
        out << "  " << d.name << ": -" << formatMoney(d.amount) << '\n';
    }
    if (r.capAdjustment > 0) {
        out << "Ограничение суммарной скидки:   +" << formatMoney(r.capAdjustment) << '\n';
    }
    out << "Всего скидка:                   -" << formatMoney(r.totalDiscount()) << '\n'
        << "ИТОГО К ОПЛАТЕ:                 " << formatMoney(r.total) << '\n'
        << line << '\n';
}

}  // namespace shop
