// main.cpp - консольное приложение "Расчёт стоимости покупки со скидками"
#include <iostream>
#include <limits>
#include <map>
#include <string>

#include "discount.h"

#ifdef _WIN32
#include <windows.h>
#endif

using namespace shop;

namespace {

std::vector<Product> makeCatalog() {
    return {
        {1, "Хлеб пшеничный", "Продукты", 15000},
        {2, "Молоко 1 л", "Продукты", 52000},
        {3, "Сыр 1 кг", "Продукты", 420000},
        {4, "Смартфон", "Электроника", 18999000},
        {5, "Наушники", "Электроника", 1250000},
        {6, "Чехол для смартфона", "Аксессуары", 300000},
        {7, "Тетрадь 48 листов", "Канцелярия", 25000},
        {8, "Ручка шариковая", "Канцелярия", 9000},
    };
}

PriceCalculator makeCalculator() {
    PriceCalculator calc(3000);  // суммарная скидка не более 30%
    calc.addLineDiscount(std::make_unique<CategoryDiscount>("Электроника", 700));
    calc.addLineDiscount(std::make_unique<BuyXPayYDiscount>("Канцелярия", 3, 2));
    calc.addLineDiscount(std::make_unique<QuantityDiscount>(10, 1000));
    calc.addCartDiscount(std::make_unique<ThresholdDiscount>(10000000, 300));
    calc.addCartDiscount(std::make_unique<PromoCodeDiscount>("STUDENT", 500));
    return calc;
}

void printCatalog(const std::vector<Product>& catalog) {
    std::cout << "\nКаталог товаров\n" << std::string(62, '-') << '\n'
              << padRight("Код", 5) << padRight("Наименование", 26) << padRight("Категория", 16)
              << padLeft("Цена", 15) << '\n' << std::string(62, '-') << '\n';
    for (const auto& p : catalog) {
        std::cout << padRight(std::to_string(p.id()), 5) << padRight(p.name(), 26)
                  << padRight(p.category(), 16) << padLeft(formatMoney(p.price()), 15) << '\n';
    }
}

bool readInt(const std::string& prompt, int& value) {
    std::cout << prompt;
    std::string text;
    if (!std::getline(std::cin, text)) return false;
    try {
        std::size_t pos = 0;
        value = std::stoi(text, &pos);
        if (pos != text.size()) value = -1;
    } catch (const std::exception&) {
        value = -1;
    }
    return true;
}

const Product* findProduct(const std::vector<Product>& catalog, int id) {
    for (const auto& p : catalog) {
        if (p.id() == id) return &p;
    }
    return nullptr;
}

void printMenu() {
    std::cout << "\n===== Расчёт стоимости покупки =====\n"
              << "1. Показать каталог\n2. Добавить товар в корзину\n"
              << "3. Удалить товар из корзины\n4. Ввести промокод\n"
              << "5. Показать чек\n0. Выход\n";
}

void runDemo(const std::vector<Product>& catalog, const PriceCalculator& calc) {
    Cart cart;
    cart.add(catalog[3], 1);  // смартфон
    cart.add(catalog[5], 2);  // чехол
    cart.add(catalog[6], 6);  // тетради
    cart.add(catalog[7], 12); // ручки
    cart.add(catalog[0], 2);  // хлеб
    cart.setPromoCode("student");
    printReceipt(std::cout, calc.calculate(cart));
}

}  // namespace

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    const auto catalog = makeCatalog();
    const auto calc = makeCalculator();

    if (argc > 1 && std::string(argv[1]) == "--demo") {
        runDemo(catalog, calc);
        return 0;
    }

    Cart cart;
    int choice = -1;
    while (true) {
        printMenu();
        if (!readInt("Выберите пункт: ", choice)) break;
        try {
            if (choice == 0) {
                break;
            } else if (choice == 1) {
                printCatalog(catalog);
            } else if (choice == 2 || choice == 3) {
                int id = 0, qty = 0;
                if (!readInt("Код товара: ", id) || !readInt("Количество: ", qty)) break;
                const Product* product = findProduct(catalog, id);
                if (!product) throw std::out_of_range("Товар с таким кодом не найден");
                if (choice == 2) cart.add(*product, qty); else cart.remove(id, qty);
                std::cout << "Готово.\n";
            } else if (choice == 4) {
                std::cout << "Промокод: ";
                std::string code;
                std::getline(std::cin, code);
                cart.setPromoCode(code);
                std::cout << "Промокод принят: " << cart.promoCode() << '\n';
            } else if (choice == 5) {
                if (cart.empty()) std::cout << "Корзина пуста.\n";
                else printReceipt(std::cout, calc.calculate(cart));
            } else {
                std::cout << "Неизвестный пункт меню.\n";
            }
        } catch (const std::exception& e) {
            std::cout << "Ошибка: " << e.what() << '\n';
        }
    }
    return 0;
}
