// tests.cpp - модульные тесты расчёта скидок
#include <iostream>

#include "discount.h"

using namespace shop;

namespace {
int passed = 0;
int failed = 0;

void report(const std::string& title, bool ok, const std::string& expected, const std::string& actual) {
    (ok ? passed : failed)++;
    std::cout << (ok ? "[ OK ] " : "[FAIL] ") << padRight(title, 52) << " ожид. "
              << padLeft(expected, 15) << " | получ. " << padLeft(actual, 15) << '\n';
}

void checkMoney(const std::string& title, Money expected, Money actual) {
    report(title, expected == actual, formatMoney(expected), formatMoney(actual));
}

void checkText(const std::string& title, const std::string& expected, const std::string& actual) {
    report(title, expected == actual, expected, actual);
}

template <typename F>
void checkThrows(const std::string& title, F action) {
    bool thrown = false;
    try {
        action();
    } catch (const std::exception&) {
        thrown = true;
    }
    report(title, thrown, "исключение", thrown ? "исключение" : "нет ошибки");
}

const Product phone(4, "Смартфон", "Электроника", 18999000);
const Product pen(8, "Ручка", "Канцелярия", 9000);
const Product copybook(7, "Тетрадь", "Канцелярия", 25000);
const Product bread(1, "Хлеб", "Продукты", 15000);
const Product case_(6, "Чехол", "Аксессуары", 300000);

PriceCalculator calculator(int capBp = 3000) {
    PriceCalculator c(capBp);
    c.addLineDiscount(std::make_unique<CategoryDiscount>("Электроника", 700));
    c.addLineDiscount(std::make_unique<BuyXPayYDiscount>("Канцелярия", 3, 2));
    c.addLineDiscount(std::make_unique<QuantityDiscount>(10, 1000));
    c.addCartDiscount(std::make_unique<ThresholdDiscount>(10000000, 300));
    c.addCartDiscount(std::make_unique<PromoCodeDiscount>("STUDENT", 500));
    return c;
}
}  // namespace

int main() {
    checkMoney("1. 5% от 0,10 тг: округление половины вверх", 1, percentOf(10, 500));
    checkMoney("2. 7% от 189 990,00 тг", 1329930, percentOf(18999000, 700));
    checkText("3. Формат суммы 1234567,89 тг", "1 234 567,89 \xE2\x82\xB8", formatMoney(123456789));

    {
        Cart cart;
        cart.add(bread, 3);
        checkMoney("4. Товар без скидок: 3 x 150,00 тг", 45000, calculator().calculate(cart).total);
    }
    {
        Cart cart;
        cart.add(phone, 1);
        checkMoney("5. Скидка на категорию: смартфон -7%", 1329930, calculator().calculate(cart).lineDiscounts);
    }
    {
        Cart cart;
        cart.add(copybook, 7);
        checkMoney("6. Акция 3 по цене 2: 7 тетрадей", 125000, calculator().calculate(cart).total);
    }
    {
        Cart cart;
        cart.add(pen, 12);
        checkMoney("7. Лучшая из скидок: 12 ручек (акция, не опт)", 72000, calculator(5000).calculate(cart).total);
        checkMoney("7а. Те же ручки при пределе 30%: скидка урезана", 75600, calculator().calculate(cart).total);
    }
    {
        Cart cart;
        cart.add(phone, 1);
        checkMoney("8. Скидка за сумму покупки (-3%) после -7%", 17138998, calculator().calculate(cart).total);
    }
    {
        Cart cart;
        cart.add(bread, 3);
        cart.setPromoCode("student");
        checkMoney("9. Промокод STUDENT (регистр не важен)", 42750, calculator().calculate(cart).total);
    }
    {
        Cart cart;
        cart.add(phone, 1);
        cart.setPromoCode("STUDENT");
        checkMoney("10. Последовательные скидки на корзину", 16282048, calculator().calculate(cart).total);
        const Receipt r = calculator(1000).calculate(cart);
        checkMoney("11. Предел скидки 10%: итоговая сумма", 17099100, r.total);
        checkMoney("12. Предел скидки 10%: размер возврата", 817052, r.capAdjustment);
    }
    {
        Cart cart;
        cart.add(phone, 1);
        cart.add(case_, 2);
        cart.add(copybook, 6);
        cart.add(pen, 12);
        cart.add(bread, 2);
        cart.setPromoCode("STUDENT");
        checkMoney("13. Комплексная корзина из 5 позиций", 17021091, calculator().calculate(cart).total);
    }
    {
        Cart cart;
        checkMoney("14. Пустая корзина", 0, calculator().calculate(cart).total);
    }
    checkThrows("15. Добавление 0 единиц", [] { Cart c; c.add(bread, 0); });
    checkThrows("16. Удаление товара, которого нет", [] { Cart c; c.remove(1, 1); });
    checkThrows("17. Удаление больше, чем в корзине", [] { Cart c; c.add(bread, 1); c.remove(1, 2); });
    checkThrows("18. Отрицательная цена товара", [] { Product p(9, "X", "Y", -1); });

    std::cout << "\nПройдено: " << passed << ", не пройдено: " << failed << '\n';
    return failed == 0 ? 0 : 1;
}
